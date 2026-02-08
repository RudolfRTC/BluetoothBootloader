import 'dart:async';
import 'dart:typed_data';
import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import '../models/firmware_info.dart';

/// OTA Service UUIDs - must match the STM32 bootloader
class OtaUuids {
  static final Guid service =
      Guid('0000fe20-cc7a-482a-984a-7f2ed5b3e58f');
  static final Guid controlChar =
      Guid('0000fe22-cc7a-482a-984a-7f2ed5b3e58f');
  static final Guid dataChar =
      Guid('0000fe24-cc7a-482a-984a-7f2ed5b3e58f');
  static final Guid statusChar =
      Guid('0000fe26-cc7a-482a-984a-7f2ed5b3e58f');
  static final Guid versionChar =
      Guid('0000fe28-cc7a-482a-984a-7f2ed5b3e58f');
}

/// OTA Commands
class OtaCommands {
  static const int startUpdate = 0x01;
  static const int stopUpdate = 0x02;
  static const int verify = 0x03;
  static const int reset = 0x04;
  static const int getInfo = 0x05;
}

/// OTA transfer state
enum OtaTransferState {
  idle,
  connecting,
  preparingTransfer,
  erasing,
  transferring,
  verifying,
  complete,
  error,
}

/// OTA firmware update service
class OtaService extends ChangeNotifier {
  BluetoothDevice? _device;
  BluetoothCharacteristic? _controlChar;
  BluetoothCharacteristic? _dataChar;
  BluetoothCharacteristic? _statusChar;
  BluetoothCharacteristic? _versionChar;

  StreamSubscription? _statusSubscription;

  // State
  OtaTransferState _state = OtaTransferState.idle;
  OtaTransferState get state => _state;

  double _progress = 0.0;
  double get progress => _progress;

  String _statusMessage = '';
  String get statusMessage => _statusMessage;

  OtaStatus _lastStatus = OtaStatus.idle;
  OtaStatus get lastStatus => _lastStatus;

  DeviceFirmwareVersion? _deviceVersion;
  DeviceFirmwareVersion? get deviceVersion => _deviceVersion;

  String _errorMessage = '';
  String get errorMessage => _errorMessage;

  /// Chunk size for data transfer (matches STM32 OTA_CHUNK_SIZE)
  /// 4 bytes for sequence number + data payload
  static const int chunkSize = 240;
  static const int headerSize = 4; // sequence number
  static const int payloadSize = chunkSize - headerSize;

  /// Delay between chunks in milliseconds
  static const int interChunkDelayMs = 10;

  /// Initialize OTA service with a connected device
  Future<bool> initialize(BluetoothDevice device) async {
    _device = device;
    _state = OtaTransferState.connecting;
    _statusMessage = 'Discovering OTA service...';
    notifyListeners();

    try {
      // Find OTA service
      final services = _device!.servicesList;
      BluetoothService? otaService;

      for (final service in services) {
        if (service.uuid == OtaUuids.service) {
          otaService = service;
          break;
        }
      }

      if (otaService == null) {
        _setError('OTA service not found on device');
        return false;
      }

      // Find characteristics
      for (final char in otaService.characteristics) {
        if (char.uuid == OtaUuids.controlChar) _controlChar = char;
        if (char.uuid == OtaUuids.dataChar) _dataChar = char;
        if (char.uuid == OtaUuids.statusChar) _statusChar = char;
        if (char.uuid == OtaUuids.versionChar) _versionChar = char;
      }

      if (_controlChar == null || _dataChar == null || _statusChar == null) {
        _setError('Missing OTA characteristics');
        return false;
      }

      // Subscribe to status notifications
      if (_statusChar!.properties.notify) {
        await _statusChar!.setNotifyValue(true);
        _statusSubscription = _statusChar!.onValueReceived.listen(_onStatusReceived);
      }

      // Read current firmware version
      await readDeviceVersion();

      _state = OtaTransferState.idle;
      _statusMessage = 'Ready';
      notifyListeners();
      return true;
    } catch (e) {
      _setError('Initialization failed: $e');
      return false;
    }
  }

  /// Read current firmware version from device
  Future<void> readDeviceVersion() async {
    if (_versionChar == null) return;

    try {
      final value = await _versionChar!.read();
      _deviceVersion = DeviceFirmwareVersion.fromBytes(Uint8List.fromList(value));
      notifyListeners();
    } catch (e) {
      debugPrint('Failed to read version: $e');
    }
  }

  /// Start firmware update
  Future<bool> startUpdate(FirmwareInfo firmware) async {
    if (_controlChar == null || _dataChar == null) {
      _setError('OTA not initialized');
      return false;
    }

    try {
      // Phase 1: Send start command
      _state = OtaTransferState.preparingTransfer;
      _progress = 0.0;
      _statusMessage = 'Starting firmware update...';
      notifyListeners();

      // Build start command packet
      final startPacket = _buildStartPacket(firmware);
      await _controlChar!.write(startPacket, withoutResponse: false);

      // Wait for device to be ready (it needs to erase flash)
      _state = OtaTransferState.erasing;
      _statusMessage = 'Erasing flash memory...';
      notifyListeners();

      // Wait for READY status from device
      final ready = await _waitForStatus(
        OtaStatus.ready,
        timeout: const Duration(seconds: 30),
      );

      if (!ready) {
        _setError('Device not ready after erase: ${_lastStatus.label}');
        return false;
      }

      // Phase 2: Transfer firmware data
      _state = OtaTransferState.transferring;
      _statusMessage = 'Transferring firmware...';
      notifyListeners();

      final success = await _transferFirmwareData(firmware);
      if (!success) return false;

      // Phase 3: Verify
      _state = OtaTransferState.verifying;
      _statusMessage = 'Verifying firmware...';
      notifyListeners();

      // Send verify command
      await _controlChar!.write(
        [OtaCommands.verify],
        withoutResponse: false,
      );

      // Wait for verification result
      final verified = await _waitForStatus(
        OtaStatus.success,
        timeout: const Duration(seconds: 15),
      );

      if (!verified) {
        _setError('Verification failed: ${_lastStatus.label}');
        return false;
      }

      // Success!
      _state = OtaTransferState.complete;
      _progress = 1.0;
      _statusMessage = 'Firmware update complete!';
      notifyListeners();

      return true;
    } catch (e) {
      _setError('Update failed: $e');
      return false;
    }
  }

  /// Reset the device after successful update
  Future<void> resetDevice() async {
    if (_controlChar == null) return;

    try {
      await _controlChar!.write(
        [OtaCommands.reset],
        withoutResponse: false,
      );
    } catch (e) {
      // Device may disconnect before we get a response
      debugPrint('Reset command sent (device may have disconnected): $e');
    }
  }

  /// Cancel ongoing update
  Future<void> cancelUpdate() async {
    if (_controlChar == null) return;

    try {
      await _controlChar!.write(
        [OtaCommands.stopUpdate],
        withoutResponse: false,
      );
    } catch (e) {
      debugPrint('Cancel command error: $e');
    }

    _state = OtaTransferState.idle;
    _progress = 0.0;
    _statusMessage = 'Update cancelled';
    notifyListeners();
  }

  /// Build the start update command packet
  Uint8List _buildStartPacket(FirmwareInfo firmware) {
    final buffer = ByteData(15);
    buffer.setUint8(0, OtaCommands.startUpdate);
    buffer.setUint32(1, firmware.size, Endian.little);
    buffer.setUint32(5, firmware.crc32, Endian.little);
    buffer.setUint16(9, firmware.versionMajor, Endian.little);
    buffer.setUint16(11, firmware.versionMinor, Endian.little);
    buffer.setUint16(13, firmware.versionPatch, Endian.little);
    return buffer.buffer.asUint8List();
  }

  /// Transfer firmware data in chunks
  Future<bool> _transferFirmwareData(FirmwareInfo firmware) async {
    final data = firmware.data;
    int offset = 0;
    int sequence = 0;

    while (offset < data.length) {
      // Calculate chunk size
      final remaining = data.length - offset;
      final thisChunkPayload = remaining > payloadSize ? payloadSize : remaining;

      // Build data packet: [sequence(4)] [data(N)]
      final packet = ByteData(headerSize + thisChunkPayload);
      packet.setUint32(0, sequence, Endian.little);

      // Copy firmware data
      for (int i = 0; i < thisChunkPayload; i++) {
        packet.setUint8(headerSize + i, data[offset + i]);
      }

      // Write to data characteristic (without response for speed)
      try {
        await _dataChar!.write(
          packet.buffer.asUint8List(),
          withoutResponse: true,
        );
      } catch (e) {
        // Retry once on failure
        await Future.delayed(const Duration(milliseconds: 50));
        try {
          await _dataChar!.write(
            packet.buffer.asUint8List(),
            withoutResponse: true,
          );
        } catch (e2) {
          _setError('Data transfer failed at offset $offset: $e2');
          return false;
        }
      }

      offset += thisChunkPayload;
      sequence++;

      // Update progress
      _progress = offset / data.length;
      _statusMessage =
          'Transferring: ${(progress * 100).toStringAsFixed(1)}% '
          '(${_formatBytes(offset)}/${_formatBytes(data.length)})';
      notifyListeners();

      // Small delay to avoid overwhelming the BLE stack
      if (sequence % 8 == 0) {
        await Future.delayed(const Duration(milliseconds: interChunkDelayMs));
      }
    }

    return true;
  }

  /// Wait for a specific status from the device
  Future<bool> _waitForStatus(
    OtaStatus expected, {
    Duration timeout = const Duration(seconds: 10),
  }) async {
    final completer = Completer<bool>();

    Timer? timer;
    StreamSubscription? sub;

    timer = Timer(timeout, () {
      if (!completer.isCompleted) {
        sub?.cancel();
        completer.complete(false);
      }
    });

    // If already at expected status
    if (_lastStatus == expected) {
      timer.cancel();
      return true;
    }

    sub = _statusChar!.onValueReceived.listen((value) {
      if (value.isNotEmpty) {
        final status = OtaStatus.fromCode(value[0]);
        if (status == expected) {
          timer?.cancel();
          sub?.cancel();
          if (!completer.isCompleted) {
            completer.complete(true);
          }
        } else if (status.isError) {
          timer?.cancel();
          sub?.cancel();
          if (!completer.isCompleted) {
            completer.complete(false);
          }
        }
      }
    });

    return completer.future;
  }

  /// Handle status notification from device
  void _onStatusReceived(List<int> value) {
    if (value.isEmpty) return;

    _lastStatus = OtaStatus.fromCode(value[0]);

    if (value.length >= 2) {
      // Second byte is device-reported progress
      debugPrint('Device status: ${_lastStatus.label}, progress: ${value[1]}%');
    }

    if (_lastStatus.isError && _state == OtaTransferState.transferring) {
      _setError('Device error: ${_lastStatus.label}');
    }

    notifyListeners();
  }

  void _setError(String message) {
    _state = OtaTransferState.error;
    _errorMessage = message;
    _statusMessage = 'Error: $message';
    debugPrint('OTA Error: $message');
    notifyListeners();
  }

  String _formatBytes(int bytes) {
    if (bytes < 1024) return '$bytes B';
    if (bytes < 1024 * 1024) return '${(bytes / 1024).toStringAsFixed(1)} KB';
    return '${(bytes / (1024 * 1024)).toStringAsFixed(1)} MB';
  }

  @override
  void dispose() {
    _statusSubscription?.cancel();
    super.dispose();
  }
}
