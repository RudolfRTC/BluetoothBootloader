package com.pcanview.util;

/**
 * Utility class for hex string parsing and formatting.
 */
public final class HexUtils {

    private HexUtils() {}

    /**
     * Parse a hex string (with or without spaces) into a byte array.
     * e.g. "DE AD BE EF" or "DEADBEEF" -> {0xDE, 0xAD, 0xBE, 0xEF}
     */
    public static byte[] hexStringToBytes(String hex) {
        hex = hex.replaceAll("\\s+", "").trim();
        if (hex.isEmpty()) return new byte[0];
        if (hex.length() % 2 != 0) {
            hex = "0" + hex; // pad with leading zero
        }
        byte[] result = new byte[hex.length() / 2];
        for (int i = 0; i < result.length; i++) {
            int high = Character.digit(hex.charAt(i * 2), 16);
            int low = Character.digit(hex.charAt(i * 2 + 1), 16);
            if (high < 0 || low < 0) {
                throw new IllegalArgumentException("Invalid hex character at position " + (i * 2));
            }
            result[i] = (byte) ((high << 4) | low);
        }
        return result;
    }

    /**
     * Format a byte array as space-separated hex string.
     */
    public static String bytesToHexString(byte[] data, int length) {
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < length && i < data.length; i++) {
            if (i > 0) sb.append(' ');
            sb.append(String.format("%02X", data[i] & 0xFF));
        }
        return sb.toString();
    }

    /**
     * Parse hex CAN ID string to integer.
     */
    public static int parseCanId(String hexId) {
        hexId = hexId.replaceAll("\\s+", "").trim();
        if (hexId.startsWith("0x") || hexId.startsWith("0X")) {
            hexId = hexId.substring(2);
        }
        return Integer.parseInt(hexId, 16);
    }

    /**
     * Validate a hex string.
     */
    public static boolean isValidHex(String hex) {
        if (hex == null) return false;
        hex = hex.replaceAll("\\s+", "").trim();
        return hex.matches("[0-9A-Fa-f]*");
    }
}
