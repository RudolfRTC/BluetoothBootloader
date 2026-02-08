import 'dart:typed_data';
import '../models/firmware_info.dart';

/// CRC32 calculation (matches STM32 bootloader's CRC32)
/// Uses IEEE 802.3 polynomial (same as zlib)
class Crc32 {
  static final List<int> _table = _generateTable();

  static List<int> _generateTable() {
    final table = List<int>.filled(256, 0);
    for (int i = 0; i < 256; i++) {
      int crc = i;
      for (int j = 0; j < 8; j++) {
        if (crc & 1 != 0) {
          crc = (crc >> 1) ^ 0xEDB88320;
        } else {
          crc = crc >> 1;
        }
      }
      table[i] = crc;
    }
    return table;
  }

  /// Calculate CRC32 of data
  static int calculate(Uint8List data) {
    int crc = 0xFFFFFFFF;
    for (int i = 0; i < data.length; i++) {
      final index = (crc ^ data[i]) & 0xFF;
      crc = (crc >> 8) ^ _table[index];
    }
    return (crc ^ 0xFFFFFFFF) & 0xFFFFFFFF;
  }
}

/// Utility to load and validate firmware files
class FirmwareUtils {
  /// Maximum firmware size (must match STM32 config)
  static const int maxFirmwareSize = 896 * 1024; // 896 KB

  /// Create FirmwareInfo from raw binary data
  static FirmwareInfo? createFromBytes({
    required String fileName,
    required Uint8List data,
    int versionMajor = 1,
    int versionMinor = 0,
    int versionPatch = 0,
  }) {
    // Validate size
    if (data.isEmpty) return null;
    if (data.length > maxFirmwareSize) return null;

    // Calculate CRC32
    final crc = Crc32.calculate(data);

    return FirmwareInfo(
      fileName: fileName,
      data: data,
      size: data.length,
      crc32: crc,
      versionMajor: versionMajor,
      versionMinor: versionMinor,
      versionPatch: versionPatch,
    );
  }

  /// Validate that the binary looks like a valid ARM firmware
  /// Checks if the first word looks like a valid stack pointer
  /// and the second word looks like a valid reset handler address
  static bool validateFirmwareBinary(Uint8List data) {
    if (data.length < 256) return false; // Too small to be real firmware

    final view = ByteData.sublistView(data);

    // First word: Initial Stack Pointer (should point to RAM: 0x20000000-0x2001FFFF)
    final sp = view.getUint32(0, Endian.little);
    if ((sp & 0xFFF00000) != 0x20000000) return false;

    // Second word: Reset Handler (should be an odd address in flash region)
    final resetHandler = view.getUint32(4, Endian.little);
    if (resetHandler < 0x08000000 || resetHandler > 0x08100000) return false;
    if (resetHandler & 1 == 0) return false; // Thumb bit must be set

    return true;
  }
}
