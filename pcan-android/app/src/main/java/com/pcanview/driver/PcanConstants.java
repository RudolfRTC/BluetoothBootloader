package com.pcanview.driver;

/**
 * Constants for PEAK PCAN-USB device protocol.
 * Based on the PCAN-USB protocol specification.
 */
public final class PcanConstants {

    private PcanConstants() {}

    // PEAK Systems USB Vendor/Product IDs
    public static final int VENDOR_ID = 0x0C72;        // 3186 decimal
    public static final int PRODUCT_ID_PCAN_USB = 0x000C;
    public static final int PRODUCT_ID_PCAN_USB_FD = 0x000D;
    public static final int PRODUCT_ID_PCAN_USB_PRO = 0x000E;
    public static final int PRODUCT_ID_PCAN_USB_PRO_FD = 0x0010;

    // USB endpoints
    public static final int EP_CMD_OUT = 0x01;
    public static final int EP_CMD_IN = 0x81;
    public static final int EP_MSG_OUT = 0x02;   // bulk out for CAN TX
    public static final int EP_MSG_IN = 0x82;    // bulk in for CAN RX

    // PCAN-USB command IDs (control messages via endpoint 1)
    public static final byte CMD_SET_BUS_PARAMS = 0x01;
    public static final byte CMD_SET_BUS_ON = 0x02;
    public static final byte CMD_SET_BUS_OFF = 0x03;
    public static final byte CMD_GET_DEVICE_ID = 0x04;
    public static final byte CMD_SET_SILENT_MODE = 0x05;
    public static final byte CMD_GET_STATUS = 0x06;
    public static final byte CMD_EXT_VER = 0x07;

    // CAN message frame byte offsets within a USB record
    public static final int REC_TYPE_OFFSET = 0;
    public static final int REC_DLC_OFFSET = 1;
    public static final int REC_TIMESTAMP_OFFSET = 2;  // 4 bytes LE
    public static final int REC_ID_OFFSET = 6;          // 4 bytes LE
    public static final int REC_DATA_OFFSET = 10;

    // Record type flags
    public static final int REC_TYPE_CAN = 0x00;
    public static final int REC_TYPE_STATUS = 0x01;
    public static final int REC_TYPE_EXT_ID = 0x02;
    public static final int REC_TYPE_RTR = 0x04;
    public static final int REC_TYPE_TX_ACK = 0x08;

    // Standard CAN bitrate register values for PCAN-USB
    // Format: { BTR0, BTR1 } for SJA1000 compatible
    public static final int[][] BITRATE_5K    = {{0xBF, 0xFF}};
    public static final int[][] BITRATE_10K   = {{0x31, 0x1C}};
    public static final int[][] BITRATE_20K   = {{0x18, 0x1C}};
    public static final int[][] BITRATE_33K   = {{0x09, 0x6F}};
    public static final int[][] BITRATE_47K   = {{0x09, 0x2F}};
    public static final int[][] BITRATE_50K   = {{0x09, 0x1C}};
    public static final int[][] BITRATE_83K   = {{0x03, 0x6F}};
    public static final int[][] BITRATE_95K   = {{0x03, 0x2F}};
    public static final int[][] BITRATE_100K  = {{0x03, 0x1C}};
    public static final int[][] BITRATE_125K  = {{0x03, 0x1C}};
    public static final int[][] BITRATE_250K  = {{0x01, 0x1C}};
    public static final int[][] BITRATE_500K  = {{0x00, 0x1C}};
    public static final int[][] BITRATE_800K  = {{0x00, 0x16}};
    public static final int[][] BITRATE_1M    = {{0x00, 0x14}};

    // USB transfer timeout (ms)
    public static final int USB_TIMEOUT = 1000;

    // Max CAN data length (classic CAN)
    public static final int MAX_CAN_DATA_LEN = 8;

    // USB bulk transfer buffer size
    public static final int USB_BUFFER_SIZE = 64;

    /**
     * Returns BTR0/BTR1 values for a given bitrate in kbps.
     */
    public static int[] getBtrForBitrate(int bitrateKbps) {
        switch (bitrateKbps) {
            case 5:    return new int[]{0xBF, 0xFF};
            case 10:   return new int[]{0x31, 0x1C};
            case 20:   return new int[]{0x18, 0x1C};
            case 33:   return new int[]{0x09, 0x6F};
            case 47:   return new int[]{0x09, 0x2F};
            case 50:   return new int[]{0x09, 0x1C};
            case 83:   return new int[]{0x03, 0x6F};
            case 95:   return new int[]{0x03, 0x2F};
            case 100:  return new int[]{0x03, 0x1C};
            case 125:  return new int[]{0x03, 0x1C};
            case 250:  return new int[]{0x01, 0x1C};
            case 500:  return new int[]{0x00, 0x1C};
            case 800:  return new int[]{0x00, 0x16};
            case 1000: return new int[]{0x00, 0x14};
            default:   return new int[]{0x00, 0x1C}; // default 500K
        }
    }

    /** Available bitrates in kbps for UI spinner */
    public static final int[] AVAILABLE_BITRATES = {
        5, 10, 20, 33, 47, 50, 83, 95, 100, 125, 250, 500, 800, 1000
    };
}
