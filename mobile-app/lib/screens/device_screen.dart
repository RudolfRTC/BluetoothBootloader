import 'package:flutter/material.dart';
import 'package:provider/provider.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import '../services/ble_service.dart';
import '../services/ota_service.dart';
import 'ota_screen.dart';

class DeviceScreen extends StatefulWidget {
  final BluetoothDevice device;
  const DeviceScreen({super.key, required this.device});

  @override
  State<DeviceScreen> createState() => _DeviceScreenState();
}

class _DeviceScreenState extends State<DeviceScreen> {
  late OtaService _otaService;
  bool _initializing = true;
  bool _otaAvailable = false;
  String _initError = '';

  @override
  void initState() {
    super.initState();
    _otaService = OtaService();
    _initializeOta();
  }

  Future<void> _initializeOta() async {
    final success = await _otaService.initialize(widget.device);
    if (mounted) {
      setState(() {
        _initializing = false;
        _otaAvailable = success;
        if (!success) {
          _initError = _otaService.errorMessage;
        }
      });
    }
  }

  @override
  void dispose() {
    _otaService.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(widget.device.platformName),
        actions: [
          IconButton(
            icon: const Icon(Icons.bluetooth_disabled),
            tooltip: 'Disconnect',
            onPressed: () async {
              await context.read<BleService>().disconnect();
              if (context.mounted) Navigator.of(context).pop();
            },
          ),
        ],
      ),
      body: _initializing
          ? const Center(
              child: Column(
                mainAxisAlignment: MainAxisAlignment.center,
                children: [
                  CircularProgressIndicator(),
                  SizedBox(height: 16),
                  Text('Initializing OTA service...'),
                ],
              ),
            )
          : _buildContent(context),
    );
  }

  Widget _buildContent(BuildContext context) {
    return SingleChildScrollView(
      padding: const EdgeInsets.all(16),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          // Device Info Card
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'Device Information',
                    style: Theme.of(context).textTheme.titleMedium,
                  ),
                  const SizedBox(height: 12),
                  _InfoRow(
                    label: 'Name',
                    value: widget.device.platformName,
                  ),
                  _InfoRow(
                    label: 'Address',
                    value: widget.device.remoteId.str,
                  ),
                  if (_otaService.deviceVersion != null)
                    _InfoRow(
                      label: 'Firmware Version',
                      value: _otaService.deviceVersion!.isValid
                          ? _otaService.deviceVersion!.versionString
                          : 'No firmware installed',
                    ),
                ],
              ),
            ),
          ),
          const SizedBox(height: 16),

          // OTA Status Card
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(
                    'OTA Update',
                    style: Theme.of(context).textTheme.titleMedium,
                  ),
                  const SizedBox(height: 12),
                  if (_otaAvailable) ...[
                    Row(
                      children: [
                        Icon(
                          Icons.check_circle,
                          color: Colors.green.shade700,
                        ),
                        const SizedBox(width: 8),
                        const Text('OTA service available'),
                      ],
                    ),
                    const SizedBox(height: 16),
                    SizedBox(
                      width: double.infinity,
                      height: 48,
                      child: FilledButton.icon(
                        onPressed: () {
                          Navigator.of(context).push(
                            MaterialPageRoute(
                              builder: (_) => OtaScreen(
                                device: widget.device,
                                otaService: _otaService,
                              ),
                            ),
                          );
                        },
                        icon: const Icon(Icons.system_update),
                        label: const Text('Start Firmware Update'),
                      ),
                    ),
                  ] else ...[
                    Row(
                      children: [
                        const Icon(Icons.error, color: Colors.red),
                        const SizedBox(width: 8),
                        Expanded(
                          child: Text(
                            _initError.isNotEmpty
                                ? _initError
                                : 'OTA service not available',
                            style: const TextStyle(color: Colors.red),
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 8),
                    const Text(
                      'Make sure the device is running the '
                      'OTA bootloader firmware.',
                      style: TextStyle(color: Colors.grey),
                    ),
                  ],
                ],
              ),
            ),
          ),
          const SizedBox(height: 16),

          // Services Card (debug info)
          Card(
            child: ExpansionTile(
              title: const Text('BLE Services'),
              children: [
                ...widget.device.servicesList.map((service) {
                  return ListTile(
                    dense: true,
                    title: Text(
                      service.uuid.str,
                      style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                    ),
                    subtitle: Text(
                      '${service.characteristics.length} characteristic(s)',
                    ),
                  );
                }),
              ],
            ),
          ),
        ],
      ),
    );
  }
}

class _InfoRow extends StatelessWidget {
  final String label;
  final String value;
  const _InfoRow({required this.label, required this.value});

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 4),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          SizedBox(
            width: 140,
            child: Text(
              label,
              style: const TextStyle(
                fontWeight: FontWeight.w500,
                color: Colors.grey,
              ),
            ),
          ),
          Expanded(child: Text(value)),
        ],
      ),
    );
  }
}
