import 'dart:typed_data';

/// Represents firmware file information
class FirmwareInfo {
  final String fileName;
  final Uint8List data;
  final int size;
  final int crc32;
  final int versionMajor;
  final int versionMinor;
  final int versionPatch;

  FirmwareInfo({
    required this.fileName,
    required this.data,
    required this.size,
    required this.crc32,
    this.versionMajor = 1,
    this.versionMinor = 0,
    this.versionPatch = 0,
  });

  String get versionString => '$versionMajor.$versionMinor.$versionPatch';

  String get sizeString {
    if (size < 1024) return '$size B';
    if (size < 1024 * 1024) return '${(size / 1024).toStringAsFixed(1)} KB';
    return '${(size / (1024 * 1024)).toStringAsFixed(1)} MB';
  }

  String get crc32Hex => '0x${crc32.toRadixString(16).toUpperCase().padLeft(8, '0')}';
}

/// Current device firmware version (read from device)
class DeviceFirmwareVersion {
  final int major;
  final int minor;
  final int patch;

  DeviceFirmwareVersion({
    required this.major,
    required this.minor,
    required this.patch,
  });

  factory DeviceFirmwareVersion.fromBytes(Uint8List bytes) {
    if (bytes.length < 12) {
      return DeviceFirmwareVersion(major: 0, minor: 0, patch: 0);
    }
    final data = ByteData.sublistView(bytes);
    return DeviceFirmwareVersion(
      major: data.getUint32(0, Endian.little),
      minor: data.getUint32(4, Endian.little),
      patch: data.getUint32(8, Endian.little),
    );
  }

  String get versionString => '$major.$minor.$patch';

  bool get isValid => !(major == 0 && minor == 0 && patch == 0);
}

/// OTA transfer status
enum OtaStatus {
  idle(0x00, 'Idle'),
  ready(0x01, 'Ready'),
  receiving(0x02, 'Receiving'),
  verifying(0x03, 'Verifying'),
  success(0x04, 'Success'),
  errorCrc(0x10, 'CRC Error'),
  errorSize(0x11, 'Size Error'),
  errorFlash(0x12, 'Flash Error'),
  errorSequence(0x13, 'Sequence Error'),
  errorTimeout(0x14, 'Timeout'),
  errorUnknown(0x1F, 'Unknown Error');

  final int code;
  final String label;
  const OtaStatus(this.code, this.label);

  static OtaStatus fromCode(int code) {
    return OtaStatus.values.firstWhere(
      (s) => s.code == code,
      orElse: () => OtaStatus.errorUnknown,
    );
  }

  bool get isError => code >= 0x10;
}
