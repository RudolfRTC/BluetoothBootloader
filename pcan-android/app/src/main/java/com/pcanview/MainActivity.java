package com.pcanview;

import android.app.AlertDialog;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.Spinner;
import android.widget.TextView;
import android.widget.Toast;

import androidx.appcompat.app.AppCompatActivity;
import androidx.appcompat.widget.Toolbar;
import androidx.recyclerview.widget.LinearLayoutManager;
import androidx.recyclerview.widget.RecyclerView;

import com.pcanview.adapter.CanMessageAdapter;
import com.pcanview.driver.CanMessage;
import com.pcanview.driver.PcanConstants;
import com.pcanview.driver.PcanUsbDriver;
import com.pcanview.util.HexUtils;

/**
 * Main activity - CAN bus trace viewer and message sender.
 * UI inspired by BusMaster / PCAN-View: trace table on top, send panel on bottom.
 */
public class MainActivity extends AppCompatActivity implements PcanUsbDriver.Listener {

    private PcanUsbDriver driver;
    private CanMessageAdapter adapter;
    private final Handler uiHandler = new Handler(Looper.getMainLooper());

    // UI elements
    private RecyclerView rvTrace;
    private TextView tvStatus;
    private TextView tvMsgCount;
    private Button btnConnect;
    private Button btnBusOnOff;
    private Button btnSend;
    private Button btnClear;
    private EditText etCanId;
    private EditText etData;
    private CheckBox cbExtended;
    private Spinner spBitrate;
    private View sendPanel;

    private boolean busActive = false;
    private int messageCount = 0;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        initViews();
        initDriver();

        // Handle USB device attach intent
        Intent intent = getIntent();
        if (intent != null && "android.hardware.usb.action.USB_DEVICE_ATTACHED".equals(intent.getAction())) {
            driver.connectFromIntent(intent);
        }
    }

    private void initViews() {
        Toolbar toolbar = findViewById(R.id.toolbar);
        setSupportActionBar(toolbar);
        if (getSupportActionBar() != null) {
            getSupportActionBar().setTitle("PCAN View");
            getSupportActionBar().setSubtitle("Disconnected");
        }

        tvStatus = findViewById(R.id.tv_status);
        tvMsgCount = findViewById(R.id.tv_msg_count);
        btnConnect = findViewById(R.id.btn_connect);
        btnBusOnOff = findViewById(R.id.btn_bus_on_off);
        btnSend = findViewById(R.id.btn_send);
        btnClear = findViewById(R.id.btn_clear);
        etCanId = findViewById(R.id.et_can_id);
        etData = findViewById(R.id.et_data);
        cbExtended = findViewById(R.id.cb_extended);
        spBitrate = findViewById(R.id.sp_bitrate);
        sendPanel = findViewById(R.id.send_panel);
        rvTrace = findViewById(R.id.rv_trace);

        // Setup trace RecyclerView
        adapter = new CanMessageAdapter();
        rvTrace.setLayoutManager(new LinearLayoutManager(this));
        rvTrace.setAdapter(adapter);
        rvTrace.setItemAnimator(null); // disable animations for performance

        // Setup bitrate spinner
        String[] bitrateLabels = new String[PcanConstants.AVAILABLE_BITRATES.length];
        for (int i = 0; i < PcanConstants.AVAILABLE_BITRATES.length; i++) {
            bitrateLabels[i] = PcanConstants.AVAILABLE_BITRATES[i] + " kbit/s";
        }
        ArrayAdapter<String> bitrateAdapter = new ArrayAdapter<>(this,
                android.R.layout.simple_spinner_item, bitrateLabels);
        bitrateAdapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spBitrate.setAdapter(bitrateAdapter);

        // Default to 500 kbit/s (index 11)
        for (int i = 0; i < PcanConstants.AVAILABLE_BITRATES.length; i++) {
            if (PcanConstants.AVAILABLE_BITRATES[i] == 500) {
                spBitrate.setSelection(i);
                break;
            }
        }

        // Button handlers
        btnConnect.setOnClickListener(v -> onConnectClick());
        btnBusOnOff.setOnClickListener(v -> onBusOnOffClick());
        btnSend.setOnClickListener(v -> onSendClick());
        btnClear.setOnClickListener(v -> onClearClick());

        // Initial state
        setBusActiveUi(false);
        tvStatus.setText("Disconnected - Connect your PCAN-USB adapter via USB OTG");
    }

    private void initDriver() {
        driver = new PcanUsbDriver(this);
        driver.setListener(this);
    }

    // --- Button handlers ---

    private void onConnectClick() {
        if (driver.isConnected()) {
            driver.disconnect();
            busActive = false;
            setBusActiveUi(false);
            tvStatus.setText("Disconnected");
            btnConnect.setText("Connect");
            if (getSupportActionBar() != null) {
                getSupportActionBar().setSubtitle("Disconnected");
            }
        } else {
            tvStatus.setText("Scanning for PCAN-USB devices...");
            driver.findAndConnect();
        }
    }

    private void onBusOnOffClick() {
        if (!driver.isConnected()) {
            Toast.makeText(this, "Connect device first", Toast.LENGTH_SHORT).show();
            return;
        }

        if (busActive) {
            driver.busOff();
        } else {
            int selectedIndex = spBitrate.getSelectedItemPosition();
            int bitrate = PcanConstants.AVAILABLE_BITRATES[selectedIndex];
            driver.setBitrate(bitrate);
            driver.busOn();
        }
    }

    private void onSendClick() {
        String idStr = etCanId.getText().toString().trim();
        String dataStr = etData.getText().toString().trim();

        if (idStr.isEmpty()) {
            etCanId.setError("Enter CAN ID");
            return;
        }

        if (!HexUtils.isValidHex(idStr)) {
            etCanId.setError("Invalid hex");
            return;
        }

        try {
            int canId = HexUtils.parseCanId(idStr);
            boolean extended = cbExtended.isChecked();

            // Validate ID range
            if (!extended && canId > 0x7FF) {
                etCanId.setError("Standard ID max: 7FF");
                return;
            }
            if (extended && canId > 0x1FFFFFFF) {
                etCanId.setError("Extended ID max: 1FFFFFFF");
                return;
            }

            byte[] data = new byte[0];
            if (!dataStr.isEmpty()) {
                if (!HexUtils.isValidHex(dataStr)) {
                    etData.setError("Invalid hex");
                    return;
                }
                data = HexUtils.hexStringToBytes(dataStr);
                if (data.length > 8) {
                    etData.setError("Max 8 bytes");
                    return;
                }
            }

            boolean sent = driver.sendMessage(canId, extended, data, data.length);
            if (!sent) {
                Toast.makeText(this, "Send failed", Toast.LENGTH_SHORT).show();
            }
        } catch (NumberFormatException e) {
            etCanId.setError("Invalid CAN ID");
        } catch (IllegalArgumentException e) {
            etData.setError("Invalid data bytes");
        }
    }

    private void onClearClick() {
        adapter.clear();
        messageCount = 0;
        tvMsgCount.setText("Messages: 0");
    }

    private void setBusActiveUi(boolean active) {
        busActive = active;
        btnBusOnOff.setText(active ? "Bus OFF" : "Bus ON");
        sendPanel.setAlpha(active ? 1.0f : 0.5f);
        btnSend.setEnabled(active);
        etCanId.setEnabled(active);
        etData.setEnabled(active);
        cbExtended.setEnabled(active);
        spBitrate.setEnabled(!active); // can't change bitrate while bus is on
    }

    // --- Menu ---

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        getMenuInflater().inflate(R.menu.main_menu, menu);
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item) {
        int id = item.getItemId();
        if (id == R.id.menu_filter) {
            showFilterDialog();
            return true;
        } else if (id == R.id.menu_autoscroll) {
            boolean newState = !adapter.isAutoScroll();
            adapter.setAutoScroll(newState);
            item.setChecked(newState);
            Toast.makeText(this, "Auto-scroll: " + (newState ? "ON" : "OFF"),
                    Toast.LENGTH_SHORT).show();
            return true;
        } else if (id == R.id.menu_about) {
            showAboutDialog();
            return true;
        }
        return super.onOptionsItemSelected(item);
    }

    private void showFilterDialog() {
        AlertDialog.Builder builder = new AlertDialog.Builder(this);
        builder.setTitle("Filter by CAN ID");

        final EditText input = new EditText(this);
        input.setHint("Enter CAN ID in hex (empty = no filter)");
        if (adapter.getFilterCanId() >= 0) {
            input.setText(String.format("%X", adapter.getFilterCanId()));
        }
        builder.setView(input);

        builder.setPositiveButton("Apply", (dialog, which) -> {
            String text = input.getText().toString().trim();
            if (text.isEmpty()) {
                adapter.setFilterCanId(-1);
                Toast.makeText(this, "Filter cleared", Toast.LENGTH_SHORT).show();
            } else {
                try {
                    int filterId = HexUtils.parseCanId(text);
                    adapter.setFilterCanId(filterId);
                    Toast.makeText(this, "Filter: ID " + String.format("%X", filterId),
                            Toast.LENGTH_SHORT).show();
                } catch (NumberFormatException e) {
                    Toast.makeText(this, "Invalid hex ID", Toast.LENGTH_SHORT).show();
                }
            }
        });

        builder.setNegativeButton("Clear Filter", (dialog, which) -> {
            adapter.setFilterCanId(-1);
            Toast.makeText(this, "Filter cleared", Toast.LENGTH_SHORT).show();
        });

        builder.setNeutralButton("Cancel", null);
        builder.show();
    }

    private void showAboutDialog() {
        new AlertDialog.Builder(this)
                .setTitle("PCAN View for Android")
                .setMessage("CAN bus analyzer for PEAK PCAN-USB adapters.\n\n" +
                        "Connect your PCAN-USB adapter via USB OTG cable.\n\n" +
                        "Supported devices:\n" +
                        "- PCAN-USB\n" +
                        "- PCAN-USB FD\n" +
                        "- PCAN-USB Pro\n" +
                        "- PCAN-USB Pro FD\n\n" +
                        "Version 1.0")
                .setPositiveButton("OK", null)
                .show();
    }

    // --- PcanUsbDriver.Listener callbacks ---

    @Override
    public void onDeviceConnected(String deviceName) {
        uiHandler.post(() -> {
            tvStatus.setText("Connected: " + deviceName);
            btnConnect.setText("Disconnect");
            if (getSupportActionBar() != null) {
                getSupportActionBar().setSubtitle(deviceName);
            }
        });
    }

    @Override
    public void onDeviceDisconnected() {
        uiHandler.post(() -> {
            tvStatus.setText("Device disconnected");
            btnConnect.setText("Connect");
            setBusActiveUi(false);
            if (getSupportActionBar() != null) {
                getSupportActionBar().setSubtitle("Disconnected");
            }
        });
    }

    @Override
    public void onMessageReceived(CanMessage message) {
        uiHandler.post(() -> {
            adapter.addMessage(message);
            messageCount++;
            tvMsgCount.setText("Messages: " + messageCount);
        });
    }

    @Override
    public void onError(String error) {
        uiHandler.post(() -> {
            tvStatus.setText("Error: " + error);
            Toast.makeText(this, error, Toast.LENGTH_LONG).show();
        });
    }

    @Override
    public void onBusOn() {
        uiHandler.post(() -> {
            setBusActiveUi(true);
            tvStatus.setText("Bus ON @ " + driver.getBitrate() + " kbit/s");
        });
    }

    @Override
    public void onBusOff() {
        uiHandler.post(() -> {
            setBusActiveUi(false);
            tvStatus.setText("Bus OFF");
        });
    }

    // --- Lifecycle ---

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if ("android.hardware.usb.action.USB_DEVICE_ATTACHED".equals(intent.getAction())) {
            driver.connectFromIntent(intent);
        }
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        if (driver != null) {
            driver.destroy();
        }
    }
}
