import 'dart:typed_data';
import 'package:flutter/material.dart';
import 'package:flutter_blue_plus/flutter_blue_plus.dart';
import 'package:file_picker/file_picker.dart';
import '../models/firmware_info.dart';
import '../services/ota_service.dart';
import '../services/firmware_utils.dart';
import '../widgets/progress_widget.dart';

class OtaScreen extends StatefulWidget {
  final BluetoothDevice device;
  final OtaService otaService;

  const OtaScreen({
    super.key,
    required this.device,
    required this.otaService,
  });

  @override
  State<OtaScreen> createState() => _OtaScreenState();
}

class _OtaScreenState extends State<OtaScreen> {
  FirmwareInfo? _firmware;
  bool _isUpdating = false;
  bool _validateBinary = true;

  // Version input controllers
  final _majorController = TextEditingController(text: '1');
  final _minorController = TextEditingController(text: '0');
  final _patchController = TextEditingController(text: '0');

  @override
  void initState() {
    super.initState();
    widget.otaService.addListener(_onOtaStateChanged);
  }

  @override
  void dispose() {
    widget.otaService.removeListener(_onOtaStateChanged);
    _majorController.dispose();
    _minorController.dispose();
    _patchController.dispose();
    super.dispose();
  }

  void _onOtaStateChanged() {
    if (mounted) setState(() {});
  }

  Future<void> _selectFirmwareFile() async {
    try {
      final result = await FilePicker.platform.pickFiles(
        type: FileType.any,
        withData: true,
        dialogTitle: 'Select firmware .bin file',
      );

      if (result == null || result.files.isEmpty) return;

      final file = result.files.first;
      if (file.bytes == null) {
        _showError('Could not read file');
        return;
      }

      // Validate file extension
      if (!file.name.endsWith('.bin')) {
        final proceed = await _showConfirmDialog(
          'File Warning',
          'The selected file does not have a .bin extension. '
          'Are you sure this is a valid firmware binary?',
        );
        if (!proceed) return;
      }

      // Validate binary content
      final data = Uint8List.fromList(file.bytes!);

      if (_validateBinary && !FirmwareUtils.validateFirmwareBinary(data)) {
        final proceed = await _showConfirmDialog(
          'Validation Warning',
          'The selected file does not appear to be a valid ARM firmware binary. '
          'The stack pointer or reset handler addresses look incorrect.\n\n'
          'This could mean:\n'
          '- The file is not compiled for the correct address (0x08020000)\n'
          '- The file is not a raw .bin firmware\n'
          '- The file is corrupted\n\n'
          'Continue anyway?',
        );
        if (!proceed) return;
      }

      // Check size
      if (data.length > FirmwareUtils.maxFirmwareSize) {
        _showError(
          'Firmware file is too large '
          '(${(data.length / 1024).toStringAsFixed(0)} KB). '
          'Maximum is ${FirmwareUtils.maxFirmwareSize ~/ 1024} KB.',
        );
        return;
      }

      setState(() {
        _firmware = FirmwareUtils.createFromBytes(
          fileName: file.name,
          data: data,
          versionMajor: int.tryParse(_majorController.text) ?? 1,
          versionMinor: int.tryParse(_minorController.text) ?? 0,
          versionPatch: int.tryParse(_patchController.text) ?? 0,
        );
      });
    } catch (e) {
      _showError('Error selecting file: $e');
    }
  }

  Future<void> _startUpdate() async {
    if (_firmware == null) return;

    final confirm = await _showConfirmDialog(
      'Start Firmware Update',
      'This will erase the current firmware on the device and upload '
      'the new firmware.\n\n'
      'File: ${_firmware!.fileName}\n'
      'Size: ${_firmware!.sizeString}\n'
      'CRC32: ${_firmware!.crc32Hex}\n'
      'Version: ${_firmware!.versionString}\n\n'
      'Do not disconnect the device during the update!\n\n'
      'Continue?',
    );

    if (!confirm) return;

    setState(() => _isUpdating = true);

    // Update firmware version from text fields
    _firmware = FirmwareUtils.createFromBytes(
      fileName: _firmware!.fileName,
      data: _firmware!.data,
      versionMajor: int.tryParse(_majorController.text) ?? 1,
      versionMinor: int.tryParse(_minorController.text) ?? 0,
      versionPatch: int.tryParse(_patchController.text) ?? 0,
    );

    final success = await widget.otaService.startUpdate(_firmware!);

    if (mounted) {
      setState(() => _isUpdating = false);

      if (success) {
        _showSuccessDialog();
      }
    }
  }

  void _showError(String message) {
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(message),
        backgroundColor: Colors.red,
        duration: const Duration(seconds: 5),
      ),
    );
  }

  Future<bool> _showConfirmDialog(String title, String message) async {
    return await showDialog<bool>(
          context: context,
          builder: (context) => AlertDialog(
            title: Text(title),
            content: Text(message),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(false),
                child: const Text('Cancel'),
              ),
              FilledButton(
                onPressed: () => Navigator.of(context).pop(true),
                child: const Text('Continue'),
              ),
            ],
          ),
        ) ??
        false;
  }

  void _showSuccessDialog() {
    showDialog(
      context: context,
      barrierDismissible: false,
      builder: (context) => AlertDialog(
        icon: const Icon(Icons.check_circle, color: Colors.green, size: 48),
        title: const Text('Update Complete!'),
        content: const Text(
          'Firmware has been successfully updated.\n'
          'Would you like to reset the device to run the new firmware?',
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: const Text('Later'),
          ),
          FilledButton(
            onPressed: () async {
              await widget.otaService.resetDevice();
              if (context.mounted) {
                Navigator.of(context).pop();
                // Go back to scan screen
                Navigator.of(context).popUntil((route) => route.isFirst);
              }
            },
            child: const Text('Reset Device'),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final otaState = widget.otaService.state;

    return Scaffold(
      appBar: AppBar(
        title: const Text('Firmware Update'),
        leading: _isUpdating
            ? const SizedBox() // Disable back button during update
            : null,
      ),
      body: SingleChildScrollView(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            // Current firmware version
            if (widget.otaService.deviceVersion != null)
              Card(
                child: Padding(
                  padding: const EdgeInsets.all(16),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        'Current Firmware',
                        style: Theme.of(context).textTheme.titleSmall,
                      ),
                      const SizedBox(height: 8),
                      Text(
                        widget.otaService.deviceVersion!.isValid
                            ? 'Version: ${widget.otaService.deviceVersion!.versionString}'
                            : 'No firmware installed',
                        style: Theme.of(context).textTheme.bodyLarge,
                      ),
                    ],
                  ),
                ),
              ),
            const SizedBox(height: 16),

            // Firmware file selection
            Card(
              child: Padding(
                padding: const EdgeInsets.all(16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      'New Firmware',
                      style: Theme.of(context).textTheme.titleSmall,
                    ),
                    const SizedBox(height: 12),

                    // File picker button
                    SizedBox(
                      width: double.infinity,
                      child: OutlinedButton.icon(
                        onPressed: _isUpdating ? null : _selectFirmwareFile,
                        icon: const Icon(Icons.folder_open),
                        label: Text(
                          _firmware != null
                              ? _firmware!.fileName
                              : 'Select .bin firmware file',
                        ),
                      ),
                    ),

                    // File info
                    if (_firmware != null) ...[
                      const SizedBox(height: 12),
                      _InfoRow(label: 'Size', value: _firmware!.sizeString),
                      _InfoRow(label: 'CRC32', value: _firmware!.crc32Hex),

                      const SizedBox(height: 12),
                      Text(
                        'Firmware Version',
                        style: Theme.of(context).textTheme.bodySmall?.copyWith(
                              color: Colors.grey,
                            ),
                      ),
                      const SizedBox(height: 8),
                      Row(
                        children: [
                          Expanded(
                            child: TextField(
                              controller: _majorController,
                              decoration: const InputDecoration(
                                labelText: 'Major',
                                border: OutlineInputBorder(),
                                isDense: true,
                              ),
                              keyboardType: TextInputType.number,
                              enabled: !_isUpdating,
                            ),
                          ),
                          const SizedBox(width: 8),
                          Expanded(
                            child: TextField(
                              controller: _minorController,
                              decoration: const InputDecoration(
                                labelText: 'Minor',
                                border: OutlineInputBorder(),
                                isDense: true,
                              ),
                              keyboardType: TextInputType.number,
                              enabled: !_isUpdating,
                            ),
                          ),
                          const SizedBox(width: 8),
                          Expanded(
                            child: TextField(
                              controller: _patchController,
                              decoration: const InputDecoration(
                                labelText: 'Patch',
                                border: OutlineInputBorder(),
                                isDense: true,
                              ),
                              keyboardType: TextInputType.number,
                              enabled: !_isUpdating,
                            ),
                          ),
                        ],
                      ),
                    ],

                    const SizedBox(height: 8),
                    SwitchListTile(
                      contentPadding: EdgeInsets.zero,
                      title: const Text('Validate binary format'),
                      subtitle: const Text('Check if file looks like valid ARM firmware'),
                      value: _validateBinary,
                      onChanged: _isUpdating
                          ? null
                          : (v) => setState(() => _validateBinary = v),
                    ),
                  ],
                ),
              ),
            ),
            const SizedBox(height: 16),

            // Progress section
            if (_isUpdating ||
                otaState == OtaTransferState.complete ||
                otaState == OtaTransferState.error)
              OtaProgressWidget(otaService: widget.otaService),

            const SizedBox(height: 24),

            // Action buttons
            if (!_isUpdating && otaState != OtaTransferState.complete)
              SizedBox(
                height: 48,
                child: FilledButton.icon(
                  onPressed: _firmware != null ? _startUpdate : null,
                  icon: const Icon(Icons.system_update),
                  label: const Text('Start Update'),
                ),
              ),

            if (_isUpdating &&
                otaState != OtaTransferState.complete &&
                otaState != OtaTransferState.error)
              SizedBox(
                height: 48,
                child: OutlinedButton.icon(
                  onPressed: () async {
                    await widget.otaService.cancelUpdate();
                    setState(() => _isUpdating = false);
                  },
                  icon: const Icon(Icons.cancel),
                  label: const Text('Cancel Update'),
                  style: OutlinedButton.styleFrom(
                    foregroundColor: Colors.red,
                  ),
                ),
              ),

            if (otaState == OtaTransferState.error)
              SizedBox(
                height: 48,
                child: FilledButton.icon(
                  onPressed: () {
                    setState(() => _isUpdating = false);
                    widget.otaService.cancelUpdate();
                  },
                  icon: const Icon(Icons.refresh),
                  label: const Text('Try Again'),
                ),
              ),
          ],
        ),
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
      padding: const EdgeInsets.symmetric(vertical: 2),
      child: Row(
        children: [
          SizedBox(
            width: 80,
            child: Text(
              label,
              style: const TextStyle(color: Colors.grey),
            ),
          ),
          Text(
            value,
            style: const TextStyle(fontFamily: 'monospace'),
          ),
        ],
      ),
    );
  }
}
