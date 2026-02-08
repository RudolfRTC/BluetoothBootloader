import 'dart:async';
import 'package:flutter/foundation.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:permission_handler/permission_handler.dart';

/// BLE Service - handles scanning and connection management
class BleService extends ChangeNotifier {
  // Scan results
  List<ScanResult> _scanResults = [];
  List<ScanResult> get scanResults => _scanResults;

  // Scanning state
  bool _isScanning = false;
  bool get isScanning => _isScanning;

  // Connected device
  BluetoothDevice? _connectedDevice;
  BluetoothDevice? get connectedDevice => _connectedDevice;

  bool _isConnected = false;
  bool get isConnected => _isConnected;

  // Connection state stream
  StreamSubscription<BluetoothConnectionState>? _connectionSubscription;
  StreamSubscription<List<ScanResult>>? _scanSubscription;

  /// Request necessary permissions for BLE
  Future<bool> requestPermissions() async {
    final statuses = await [
      Permission.bluetoothScan,
      Permission.bluetoothConnect,
      Permission.location,
    ].request();

    return statuses.values.every(
      (status) => status.isGranted || status.isLimited,
    );
  }

  /// Check if Bluetooth is on
  Future<bool> isBluetoothOn() async {
    final state = await FlutterBluePlus.adapterState.first;
    return state == BluetoothAdapterState.on;
  }

  /// Start scanning for BLE devices
  Future<void> startScan({Duration timeout = const Duration(seconds: 10)}) async {
    if (_isScanning) return;

    // Check permissions
    final hasPermissions = await requestPermissions();
    if (!hasPermissions) {
      debugPrint('BLE permissions not granted');
      return;
    }

    // Check bluetooth state
    if (!await isBluetoothOn()) {
      debugPrint('Bluetooth is not enabled');
      return;
    }

    _scanResults = [];
    _isScanning = true;
    notifyListeners();

    // Listen for scan results
    _scanSubscription = FlutterBluePlus.onScanResults.listen((results) {
      _scanResults = results
          .where((r) => r.device.platformName.isNotEmpty)
          .toList()
        ..sort((a, b) => b.rssi.compareTo(a.rssi));
      notifyListeners();
    });

    // Start scan
    await FlutterBluePlus.startScan(
      timeout: timeout,
      androidUsesFineLocation: true,
    );

    _isScanning = false;
    notifyListeners();
  }

  /// Stop scanning
  Future<void> stopScan() async {
    await FlutterBluePlus.stopScan();
    _scanSubscription?.cancel();
    _isScanning = false;
    notifyListeners();
  }

  /// Connect to a BLE device
  Future<bool> connect(BluetoothDevice device) async {
    try {
      // Cancel any existing connection
      if (_isConnected && _connectedDevice != null) {
        await disconnect();
      }

      // Connect with timeout
      await device.connect(
        timeout: const Duration(seconds: 15),
        autoConnect: false,
      );

      _connectedDevice = device;
      _isConnected = true;

      // Listen for disconnection
      _connectionSubscription = device.connectionState.listen((state) {
        if (state == BluetoothConnectionState.disconnected) {
          _isConnected = false;
          _connectedDevice = null;
          _connectionSubscription?.cancel();
          notifyListeners();
        }
      });

      // Request higher MTU for faster transfers
      if (!kIsWeb) {
        await device.requestMtu(247);
      }

      // Discover services
      await device.discoverServices();

      notifyListeners();
      return true;
    } catch (e) {
      debugPrint('Connection failed: $e');
      _isConnected = false;
      _connectedDevice = null;
      notifyListeners();
      return false;
    }
  }

  /// Disconnect from current device
  Future<void> disconnect() async {
    try {
      _connectionSubscription?.cancel();
      if (_connectedDevice != null) {
        await _connectedDevice!.disconnect();
      }
    } catch (e) {
      debugPrint('Disconnect error: $e');
    }
    _isConnected = false;
    _connectedDevice = null;
    notifyListeners();
  }

  @override
  void dispose() {
    _scanSubscription?.cancel();
    _connectionSubscription?.cancel();
    disconnect();
    super.dispose();
  }
}
