package com.pcanview.driver;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbEndpoint;
import android.hardware.usb.UsbInterface;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.util.Log;

import java.util.HashMap;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * USB Host driver for PEAK PCAN-USB CAN interface adapters.
 *
 * Handles USB device enumeration, permission requests, connection setup,
 * bitrate configuration, and CAN message send/receive via bulk transfers.
 */
public class PcanUsbDriver {

    private static final String TAG = "PcanUsbDriver";
    private static final String ACTION_USB_PERMISSION = "com.pcanview.USB_PERMISSION";

    public interface Listener {
        void onDeviceConnected(String deviceName);
        void onDeviceDisconnected();
        void onMessageReceived(CanMessage message);
        void onError(String error);
        void onBusOn();
        void onBusOff();
    }

    private final Context context;
    private final UsbManager usbManager;
    private Listener listener;

    private UsbDevice device;
    private UsbDeviceConnection connection;
    private UsbInterface usbInterface;
    private UsbEndpoint epMsgIn;   // bulk IN  (CAN RX)
    private UsbEndpoint epMsgOut;  // bulk OUT (CAN TX)
    private UsbEndpoint epCmdIn;   // bulk IN  (command responses)
    private UsbEndpoint epCmdOut;  // bulk OUT (commands)

    private Thread rxThread;
    private final AtomicBoolean receiving = new AtomicBoolean(false);
    private int bitrateKbps = 500;
    private long startTimestamp;

    private final BroadcastReceiver usbReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            String action = intent.getAction();
            if (ACTION_USB_PERMISSION.equals(action)) {
                synchronized (PcanUsbDriver.this) {
                    UsbDevice dev = intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
                    if (intent.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false)) {
                        if (dev != null) {
                            connectDevice(dev);
                        }
                    } else {
                        if (listener != null) {
                            listener.onError("USB permission denied");
                        }
                    }
                }
            } else if (UsbManager.ACTION_USB_DEVICE_DETACHED.equals(action)) {
                UsbDevice dev = intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
                if (dev != null && device != null && dev.getDeviceId() == device.getDeviceId()) {
                    disconnect();
                    if (listener != null) {
                        listener.onDeviceDisconnected();
                    }
                }
            }
        }
    };

    public PcanUsbDriver(Context context) {
        this.context = context;
        this.usbManager = (UsbManager) context.getSystemService(Context.USB_SERVICE);

        IntentFilter filter = new IntentFilter();
        filter.addAction(ACTION_USB_PERMISSION);
        filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            context.registerReceiver(usbReceiver, filter, Context.RECEIVER_NOT_EXPORTED);
        } else {
            context.registerReceiver(usbReceiver, filter);
        }
    }

    public void setListener(Listener listener) {
        this.listener = listener;
    }

    public void setBitrate(int bitrateKbps) {
        this.bitrateKbps = bitrateKbps;
    }

    public int getBitrate() {
        return bitrateKbps;
    }

    /**
     * Scan for connected PCAN-USB devices and request permission.
     * Returns true if a device was found.
     */
    public boolean findAndConnect() {
        HashMap<String, UsbDevice> deviceList = usbManager.getDeviceList();
        for (UsbDevice dev : deviceList.values()) {
            if (isPcanDevice(dev)) {
                Log.i(TAG, "Found PCAN device: " + dev.getDeviceName());
                if (usbManager.hasPermission(dev)) {
                    connectDevice(dev);
                } else {
                    int flags = 0;
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                        flags = PendingIntent.FLAG_MUTABLE;
                    }
                    PendingIntent pi = PendingIntent.getBroadcast(context, 0,
                            new Intent(ACTION_USB_PERMISSION), flags);
                    usbManager.requestPermission(dev, pi);
                }
                return true;
            }
        }
        if (listener != null) {
            listener.onError("No PCAN-USB device found. Connect your adapter via USB OTG.");
        }
        return false;
    }

    /**
     * Connect to a specific USB device (called from intent or after permission).
     */
    public void connectFromIntent(Intent intent) {
        UsbDevice dev = intent.getParcelableExtra(UsbManager.EXTRA_DEVICE);
        if (dev != null && isPcanDevice(dev)) {
            if (usbManager.hasPermission(dev)) {
                connectDevice(dev);
            } else {
                int flags = 0;
                if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                    flags = PendingIntent.FLAG_MUTABLE;
                }
                PendingIntent pi = PendingIntent.getBroadcast(context, 0,
                        new Intent(ACTION_USB_PERMISSION), flags);
                usbManager.requestPermission(dev, pi);
            }
        }
    }

    private boolean isPcanDevice(UsbDevice dev) {
        if (dev.getVendorId() != PcanConstants.VENDOR_ID) return false;
        int pid = dev.getProductId();
        return pid == PcanConstants.PRODUCT_ID_PCAN_USB
            || pid == PcanConstants.PRODUCT_ID_PCAN_USB_FD
            || pid == PcanConstants.PRODUCT_ID_PCAN_USB_PRO
            || pid == PcanConstants.PRODUCT_ID_PCAN_USB_PRO_FD;
    }

    private void connectDevice(UsbDevice dev) {
        try {
            this.device = dev;

            // Find the correct interface (interface 0 is typically CAN)
            usbInterface = dev.getInterface(0);

            connection = usbManager.openDevice(dev);
            if (connection == null) {
                if (listener != null) listener.onError("Failed to open USB device");
                return;
            }

            if (!connection.claimInterface(usbInterface, true)) {
                if (listener != null) listener.onError("Failed to claim USB interface");
                connection.close();
                connection = null;
                return;
            }

            // Find endpoints
            for (int i = 0; i < usbInterface.getEndpointCount(); i++) {
                UsbEndpoint ep = usbInterface.getEndpoint(i);
                int addr = ep.getAddress();
                if (addr == PcanConstants.EP_MSG_IN) {
                    epMsgIn = ep;
                } else if (addr == PcanConstants.EP_MSG_OUT) {
                    epMsgOut = ep;
                } else if (addr == PcanConstants.EP_CMD_IN) {
                    epCmdIn = ep;
                } else if (addr == PcanConstants.EP_CMD_OUT) {
                    epCmdOut = ep;
                }
            }

            // Fallback: if we don't have separate cmd/msg endpoints, use what we find
            if (epMsgIn == null || epMsgOut == null) {
                for (int i = 0; i < usbInterface.getEndpointCount(); i++) {
                    UsbEndpoint ep = usbInterface.getEndpoint(i);
                    if (ep.getDirection() == android.hardware.usb.UsbConstants.USB_DIR_IN) {
                        if (epMsgIn == null) epMsgIn = ep;
                    } else {
                        if (epMsgOut == null) epMsgOut = ep;
                    }
                }
            }

            if (epMsgIn == null || epMsgOut == null) {
                if (listener != null) listener.onError("USB endpoints not found");
                disconnect();
                return;
            }

            String name = dev.getProductName();
            if (name == null) name = "PCAN-USB";
            Log.i(TAG, "Connected to " + name);

            if (listener != null) {
                listener.onDeviceConnected(name +
                    " (VID:" + String.format("%04X", dev.getVendorId()) +
                    " PID:" + String.format("%04X", dev.getProductId()) + ")");
            }
        } catch (Exception e) {
            Log.e(TAG, "Connection error", e);
            if (listener != null) listener.onError("Connection error: " + e.getMessage());
        }
    }

    /**
     * Set bitrate and start the CAN bus (bus-on).
     */
    public boolean busOn() {
        if (connection == null || epMsgOut == null) {
            if (listener != null) listener.onError("Device not connected");
            return false;
        }

        try {
            // Send SET_BUS_PARAMS command
            int[] btr = PcanConstants.getBtrForBitrate(bitrateKbps);
            byte[] cmdBitrate = new byte[16];
            cmdBitrate[0] = PcanConstants.CMD_SET_BUS_PARAMS;
            cmdBitrate[1] = 0x02; // length
            cmdBitrate[2] = (byte) btr[0]; // BTR0
            cmdBitrate[3] = (byte) btr[1]; // BTR1

            if (epCmdOut != null) {
                int sent = connection.bulkTransfer(epCmdOut, cmdBitrate, cmdBitrate.length,
                        PcanConstants.USB_TIMEOUT);
                if (sent < 0) {
                    Log.w(TAG, "Failed to send bitrate command, trying msg endpoint");
                }
            }

            // Send BUS_ON command
            byte[] cmdBusOn = new byte[16];
            cmdBusOn[0] = PcanConstants.CMD_SET_BUS_ON;
            cmdBusOn[1] = 0x00;

            if (epCmdOut != null) {
                connection.bulkTransfer(epCmdOut, cmdBusOn, cmdBusOn.length,
                        PcanConstants.USB_TIMEOUT);
            }

            startTimestamp = System.nanoTime() / 1000; // microseconds
            startReceiving();

            if (listener != null) listener.onBusOn();
            return true;
        } catch (Exception e) {
            Log.e(TAG, "Bus ON error", e);
            if (listener != null) listener.onError("Bus ON failed: " + e.getMessage());
            return false;
        }
    }

    /**
     * Stop the CAN bus (bus-off).
     */
    public void busOff() {
        stopReceiving();

        if (connection != null && epCmdOut != null) {
            try {
                byte[] cmdBusOff = new byte[16];
                cmdBusOff[0] = PcanConstants.CMD_SET_BUS_OFF;
                cmdBusOff[1] = 0x00;
                connection.bulkTransfer(epCmdOut, cmdBusOff, cmdBusOff.length,
                        PcanConstants.USB_TIMEOUT);
            } catch (Exception e) {
                Log.e(TAG, "Bus OFF error", e);
            }
        }

        if (listener != null) listener.onBusOff();
    }

    /**
     * Send a CAN message.
     */
    public boolean sendMessage(int canId, boolean extended, byte[] data, int dlc) {
        if (connection == null || epMsgOut == null) return false;
        if (dlc > PcanConstants.MAX_CAN_DATA_LEN) dlc = PcanConstants.MAX_CAN_DATA_LEN;

        try {
            byte[] buf = new byte[PcanConstants.USB_BUFFER_SIZE];

            // Record type
            byte recType = PcanConstants.REC_TYPE_CAN;
            if (extended) recType |= PcanConstants.REC_TYPE_EXT_ID;
            buf[PcanConstants.REC_TYPE_OFFSET] = recType;

            // DLC
            buf[PcanConstants.REC_DLC_OFFSET] = (byte) dlc;

            // Timestamp (0 for TX)
            buf[PcanConstants.REC_TIMESTAMP_OFFSET] = 0;
            buf[PcanConstants.REC_TIMESTAMP_OFFSET + 1] = 0;
            buf[PcanConstants.REC_TIMESTAMP_OFFSET + 2] = 0;
            buf[PcanConstants.REC_TIMESTAMP_OFFSET + 3] = 0;

            // CAN ID (little-endian)
            buf[PcanConstants.REC_ID_OFFSET] = (byte) (canId & 0xFF);
            buf[PcanConstants.REC_ID_OFFSET + 1] = (byte) ((canId >> 8) & 0xFF);
            buf[PcanConstants.REC_ID_OFFSET + 2] = (byte) ((canId >> 16) & 0xFF);
            buf[PcanConstants.REC_ID_OFFSET + 3] = (byte) ((canId >> 24) & 0xFF);

            // Data bytes
            for (int i = 0; i < dlc && i < data.length; i++) {
                buf[PcanConstants.REC_DATA_OFFSET + i] = data[i];
            }

            int sent = connection.bulkTransfer(epMsgOut, buf, buf.length,
                    PcanConstants.USB_TIMEOUT);

            if (sent > 0) {
                // Create local echo of TX message
                long ts = (System.nanoTime() / 1000) - startTimestamp;
                int type = extended ? CanMessage.TYPE_EXTENDED : CanMessage.TYPE_STANDARD;
                CanMessage txMsg = new CanMessage(ts, canId, type, data, dlc, true);
                if (listener != null) listener.onMessageReceived(txMsg);
                return true;
            }
            return false;
        } catch (Exception e) {
            Log.e(TAG, "Send error", e);
            return false;
        }
    }

    private void startReceiving() {
        if (receiving.get()) return;
        receiving.set(true);

        rxThread = new Thread(() -> {
            byte[] buffer = new byte[PcanConstants.USB_BUFFER_SIZE];
            while (receiving.get() && connection != null) {
                try {
                    int received = connection.bulkTransfer(epMsgIn, buffer, buffer.length, 100);
                    if (received > 0) {
                        parseReceivedData(buffer, received);
                    }
                } catch (Exception e) {
                    if (receiving.get()) {
                        Log.e(TAG, "RX error", e);
                    }
                }
            }
        }, "PCAN-RX");
        rxThread.setDaemon(true);
        rxThread.start();
    }

    private void stopReceiving() {
        receiving.set(false);
        if (rxThread != null) {
            rxThread.interrupt();
            try {
                rxThread.join(2000);
            } catch (InterruptedException ignored) {}
            rxThread = null;
        }
    }

    private void parseReceivedData(byte[] buffer, int length) {
        if (length < PcanConstants.REC_DATA_OFFSET) return;

        try {
            byte recType = buffer[PcanConstants.REC_TYPE_OFFSET];

            // Skip status messages
            if ((recType & PcanConstants.REC_TYPE_STATUS) != 0) return;

            int dlc = buffer[PcanConstants.REC_DLC_OFFSET] & 0x0F;
            if (dlc > PcanConstants.MAX_CAN_DATA_LEN) dlc = PcanConstants.MAX_CAN_DATA_LEN;

            // Timestamp (little-endian, 4 bytes)
            long ts = (buffer[PcanConstants.REC_TIMESTAMP_OFFSET] & 0xFFL)
                    | ((buffer[PcanConstants.REC_TIMESTAMP_OFFSET + 1] & 0xFFL) << 8)
                    | ((buffer[PcanConstants.REC_TIMESTAMP_OFFSET + 2] & 0xFFL) << 16)
                    | ((buffer[PcanConstants.REC_TIMESTAMP_OFFSET + 3] & 0xFFL) << 24);

            // CAN ID (little-endian, 4 bytes)
            int canId = (buffer[PcanConstants.REC_ID_OFFSET] & 0xFF)
                    | ((buffer[PcanConstants.REC_ID_OFFSET + 1] & 0xFF) << 8)
                    | ((buffer[PcanConstants.REC_ID_OFFSET + 2] & 0xFF) << 16)
                    | ((buffer[PcanConstants.REC_ID_OFFSET + 3] & 0xFF) << 24);

            // Determine message type
            int type = CanMessage.TYPE_STANDARD;
            if ((recType & PcanConstants.REC_TYPE_EXT_ID) != 0) {
                type = CanMessage.TYPE_EXTENDED;
            } else if ((recType & PcanConstants.REC_TYPE_RTR) != 0) {
                type = CanMessage.TYPE_RTR;
            }

            boolean isTx = (recType & PcanConstants.REC_TYPE_TX_ACK) != 0;

            // Extract data bytes
            byte[] data = new byte[dlc];
            int dataEnd = Math.min(PcanConstants.REC_DATA_OFFSET + dlc, length);
            int copyLen = dataEnd - PcanConstants.REC_DATA_OFFSET;
            if (copyLen > 0) {
                System.arraycopy(buffer, PcanConstants.REC_DATA_OFFSET, data, 0, copyLen);
            }

            CanMessage msg = new CanMessage(ts, canId, type, data, dlc, isTx);
            if (listener != null) {
                listener.onMessageReceived(msg);
            }
        } catch (Exception e) {
            Log.e(TAG, "Parse error", e);
        }
    }

    /**
     * Disconnect and release all USB resources.
     */
    public void disconnect() {
        stopReceiving();

        if (connection != null) {
            if (usbInterface != null) {
                connection.releaseInterface(usbInterface);
            }
            connection.close();
            connection = null;
        }
        device = null;
        usbInterface = null;
        epMsgIn = null;
        epMsgOut = null;
        epCmdIn = null;
        epCmdOut = null;
    }

    /**
     * Unregister broadcast receiver. Call from Activity.onDestroy().
     */
    public void destroy() {
        disconnect();
        try {
            context.unregisterReceiver(usbReceiver);
        } catch (Exception ignored) {}
    }

    public boolean isConnected() {
        return connection != null;
    }

    public String getDeviceName() {
        if (device != null) {
            String name = device.getProductName();
            return name != null ? name : "PCAN-USB";
        }
        return null;
    }
}
