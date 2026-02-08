import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import '../services/ble_service.dart';
import 'device_screen.dart';

class ScanScreen extends StatefulWidget {
  const ScanScreen({super.key});

  @override
  State<ScanScreen> createState() => _ScanScreenState();
}

class _ScanScreenState extends State<ScanScreen> {
  @override
  void initState() {
    super.initState();
    // Start scanning when screen opens
    WidgetsBinding.instance.addPostFrameCallback((_) {
      context.read<BleService>().startScan();
    });
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('STM32 OTA Updater'),
        actions: [
          Consumer<BleService>(
            builder: (context, ble, _) {
              if (ble.isScanning) {
                return const Padding(
                  padding: EdgeInsets.all(16.0),
                  child: SizedBox(
                    width: 20,
                    height: 20,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  ),
                );
              }
              return IconButton(
                icon: const Icon(Icons.refresh),
                onPressed: () => ble.startScan(),
                tooltip: 'Scan again',
              );
            },
          ),
        ],
      ),
      body: Consumer<BleService>(
        builder: (context, ble, _) {
          if (ble.scanResults.isEmpty && ble.isScanning) {
            return const Center(
              child: Column(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  CircularProgressIndicator(),
                  SizedBox(height: 16),
                  Text('Scanning for BLE devices...'),
                ],
              ),
            );
          }

          if (ble.scanResults.isEmpty && !ble.isScanning) {
            return Center(
              child: Column(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  const Icon(
                    Icons.bluetooth_searching,
                    size: 64,
                    color: Colors.grey,
                  ),
                  const SizedBox(height: 16),
                  const Text(
                    'No devices found',
                    style: TextStyle(fontSize: 18, color: Colors.grey),
                  ),
                  const SizedBox(height: 8),
                  const Text(
                    'Make sure your STM32 device is\nin bootloader mode and nearby',
                    textAlign: TextAlign.center,
                    style: TextStyle(color: Colors.grey),
                  ),
                  const SizedBox(height: 24),
                  ElevatedButton.icon(
                    onPressed: () => ble.startScan(),
                    icon: const Icon(Icons.refresh),
                    label: const Text('Scan Again'),
                  ),
                ],
              ),
            );
          }

          return RefreshIndicator(
            onRefresh: () async {
              await ble.stopScan();
              await ble.startScan();
            },
            child: ListView.builder(
              padding: const EdgeInsets.all(8),
              itemCount: ble.scanResults.length,
              itemBuilder: (context, index) {
                final result = ble.scanResults[index];
                return _DeviceCard(
                  result: result,
                  onTap: () => _connectToDevice(context, result.device),
                );
              },
            ),
          );
        },
      ),
      bottomNavigationBar: Consumer<BleService>(
        builder: (context, ble, _) {
          return SafeArea(
            child: Padding(
              padding: const EdgeInsets.all(16.0),
              child: Text(
                ble.isScanning
                    ? 'Scanning...'
                    : '${ble.scanResults.length} device(s) found',
                textAlign: TextAlign.center,
                style: Theme.of(context).textTheme.bodySmall,
              ),
            ),
          );
        },
      ),
    );
  }

  Future<void> _connectToDevice(
    BuildContext context,
    BluetoothDevice device,
  ) async {
    final ble = context.read<BleService>();

    // Stop scanning
    await ble.stopScan();

    // Show connecting dialog
    if (!context.mounted) return;
    showDialog(
      context: context,
      barrierDismissible: false,
      builder: (_) => const AlertDialog(
        content: Row(
          children: [
            CircularProgressIndicator(),
            SizedBox(width: 20),
            Text('Connecting...'),
          ],
        ),
      ),
    );

    final success = await ble.connect(device);

    if (!context.mounted) return;
    Navigator.of(context).pop(); // Dismiss dialog

    if (success) {
      Navigator.of(context).push(
        MaterialPageRoute(
          builder: (_) => DeviceScreen(device: device),
        ),
      );
    } else {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(
          content: Text('Failed to connect to device'),
          backgroundColor: Colors.red,
        ),
      );
    }
  }
}

class _DeviceCard extends StatelessWidget {
  final ScanResult result;
  final VoidCallback onTap;

  const _DeviceCard({required this.result, required this.onTap});

  @override
  Widget build(BuildContext context) {
    final isStm32Ota = result.device.platformName.contains('STM32OTA');

    return Card(
      elevation: isStm32Ota ? 3 : 1,
      color: isStm32Ota
          ? Theme.of(context).colorScheme.primaryContainer
          : null,
      child: ListTile(
        leading: Icon(
          Icons.bluetooth,
          color: isStm32Ota
              ? Theme.of(context).colorScheme.primary
              : Colors.grey,
          size: 32,
        ),
        title: Text(
          result.device.platformName,
          style: TextStyle(
            fontWeight: isStm32Ota ? FontWeight.bold : FontWeight.normal,
          ),
        ),
        subtitle: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Text(
              result.device.remoteId.str,
              style: Theme.of(context).textTheme.bodySmall,
            ),
            if (isStm32Ota)
              Text(
                'STM32 OTA Bootloader',
                style: TextStyle(
                  color: Theme.of(context).colorScheme.primary,
                  fontWeight: FontWeight.w500,
                ),
              ),
          ],
        ),
        trailing: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            _RssiIndicator(rssi: result.rssi),
            Text(
              '${result.rssi} dBm',
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ],
        ),
        onTap: onTap,
      ),
    );
  }
}

class _RssiIndicator extends StatelessWidget {
  final int rssi;
  const _RssiIndicator({required this.rssi});

  @override
  Widget build(BuildContext context) {
    IconData icon;
    Color color;

    if (rssi >= -60) {
      icon = Icons.signal_cellular_4_bar;
      color = Colors.green;
    } else if (rssi >= -75) {
      icon = Icons.signal_cellular_alt;
      color = Colors.orange;
    } else {
      icon = Icons.signal_cellular_alt_1_bar;
      color = Colors.red;
    }

    return Icon(icon, color: color, size: 20);
  }
}
