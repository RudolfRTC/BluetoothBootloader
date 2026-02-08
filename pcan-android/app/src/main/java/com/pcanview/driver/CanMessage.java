package com.pcanview.driver;

/**
 * Represents a single CAN bus message (frame).
 */
public class CanMessage {
    public static final int TYPE_STANDARD = 0;
    public static final int TYPE_EXTENDED = 1;
    public static final int TYPE_RTR = 2;

    private final long timestamp;  // microseconds
    private final int id;
    private final int type;        // standard / extended / RTR
    private final byte[] data;
    private final int dlc;
    private final boolean tx;      // true = sent, false = received

    public CanMessage(long timestamp, int id, int type, byte[] data, int dlc, boolean tx) {
        this.timestamp = timestamp;
        this.id = id;
        this.type = type;
        this.data = data != null ? data.clone() : new byte[0];
        this.dlc = dlc;
        this.tx = tx;
    }

    public long getTimestamp() { return timestamp; }
    public int getId() { return id; }
    public int getType() { return type; }
    public byte[] getData() { return data; }
    public int getDlc() { return dlc; }
    public boolean isTx() { return tx; }

    public String getIdHex() {
        if (type == TYPE_EXTENDED) {
            return String.format("%08X", id);
        }
        return String.format("%03X", id);
    }

    public String getDataHex() {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < dlc && i < data.length; i++) {
            if (i > 0) sb.append(' ');
            sb.append(String.format("%02X", data[i] & 0xFF));
        }
        return sb.toString();
    }

    public String getTimestampFormatted() {
        double seconds = timestamp / 1_000_000.0;
        return String.format("%.6f", seconds);
    }

    public String getTypeString() {
        switch (type) {
            case TYPE_EXTENDED: return "EXT";
            case TYPE_RTR: return "RTR";
            default: return "STD";
        }
    }
}
