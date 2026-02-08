import 'package:flutter/material.dart';
import '../services/ota_service.dart';

class OtaProgressWidget extends StatelessWidget {
  final OtaService otaService;

  const OtaProgressWidget({super.key, required this.otaService});

  @override
  Widget build(BuildContext context) {
    final state = otaService.state;
    final progress = otaService.progress;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                _stateIcon(state),
                const SizedBox(width: 12),
                Expanded(
                  child: Text(
                    _stateTitle(state),
                    style: Theme.of(context).textTheme.titleSmall,
                  ),
                ),
                if (state == OtaTransferState.transferring)
                  Text(
                    '${(progress * 100).toStringAsFixed(1)}%',
                    style: Theme.of(context).textTheme.titleSmall?.copyWith(
                          fontWeight: FontWeight.bold,
                        ),
                  ),
              ],
            ),
            const SizedBox(height: 12),

            // Progress bar
            ClipRRect(
              borderRadius: BorderRadius.circular(8),
              child: LinearProgressIndicator(
                value: _isIndeterminate(state) ? null : progress,
                minHeight: 12,
                backgroundColor: Colors.grey.shade200,
                valueColor: AlwaysStoppedAnimation<Color>(
                  _progressColor(state),
                ),
              ),
            ),
            const SizedBox(height: 8),

            // Status message
            Text(
              otaService.statusMessage,
              style: Theme.of(context).textTheme.bodySmall?.copyWith(
                    color: state == OtaTransferState.error
                        ? Colors.red
                        : Colors.grey,
                  ),
            ),

            // Step indicators
            const SizedBox(height: 16),
            _StepIndicator(
              label: 'Prepare & Erase Flash',
              isActive: state == OtaTransferState.erasing ||
                  state == OtaTransferState.preparingTransfer,
              isComplete: _isStepComplete(state, OtaTransferState.erasing),
              isError: state == OtaTransferState.error,
            ),
            _StepIndicator(
              label: 'Transfer Firmware Data',
              isActive: state == OtaTransferState.transferring,
              isComplete: _isStepComplete(state, OtaTransferState.transferring),
              isError: state == OtaTransferState.error,
            ),
            _StepIndicator(
              label: 'Verify Firmware (CRC32)',
              isActive: state == OtaTransferState.verifying,
              isComplete: _isStepComplete(state, OtaTransferState.verifying),
              isError: state == OtaTransferState.error,
            ),
            _StepIndicator(
              label: 'Update Complete',
              isActive: false,
              isComplete: state == OtaTransferState.complete,
              isError: false,
            ),
          ],
        ),
      ),
    );
  }

  bool _isIndeterminate(OtaTransferState state) {
    return state == OtaTransferState.connecting ||
        state == OtaTransferState.preparingTransfer ||
        state == OtaTransferState.erasing ||
        state == OtaTransferState.verifying;
  }

  bool _isStepComplete(OtaTransferState current, OtaTransferState step) {
    const order = [
      OtaTransferState.erasing,
      OtaTransferState.transferring,
      OtaTransferState.verifying,
      OtaTransferState.complete,
    ];

    final currentIdx = order.indexOf(current);
    final stepIdx = order.indexOf(step);

    if (currentIdx == -1 || stepIdx == -1) return false;
    return currentIdx > stepIdx;
  }

  Widget _stateIcon(OtaTransferState state) {
    switch (state) {
      case OtaTransferState.complete:
        return const Icon(Icons.check_circle, color: Colors.green, size: 28);
      case OtaTransferState.error:
        return const Icon(Icons.error, color: Colors.red, size: 28);
      default:
        return SizedBox(
          width: 28,
          height: 28,
          child: CircularProgressIndicator(
            strokeWidth: 3,
            valueColor: AlwaysStoppedAnimation<Color>(
              _progressColor(state),
            ),
          ),
        );
    }
  }

  String _stateTitle(OtaTransferState state) {
    switch (state) {
      case OtaTransferState.idle:
        return 'Ready';
      case OtaTransferState.connecting:
        return 'Connecting...';
      case OtaTransferState.preparingTransfer:
        return 'Preparing...';
      case OtaTransferState.erasing:
        return 'Erasing Flash...';
      case OtaTransferState.transferring:
        return 'Transferring Firmware...';
      case OtaTransferState.verifying:
        return 'Verifying...';
      case OtaTransferState.complete:
        return 'Update Complete';
      case OtaTransferState.error:
        return 'Update Failed';
    }
  }

  Color _progressColor(OtaTransferState state) {
    switch (state) {
      case OtaTransferState.complete:
        return Colors.green;
      case OtaTransferState.error:
        return Colors.red;
      default:
        return Colors.blue;
    }
  }
}

class _StepIndicator extends StatelessWidget {
  final String label;
  final bool isActive;
  final bool isComplete;
  final bool isError;

  const _StepIndicator({
    required this.label,
    required this.isActive,
    required this.isComplete,
    required this.isError,
  });

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 4),
      child: Row(
        children: [
          SizedBox(
            width: 24,
            height: 24,
            child: _buildIcon(),
          ),
          const SizedBox(width: 12),
          Text(
            label,
            style: TextStyle(
              color: isComplete
                  ? Colors.green.shade700
                  : isActive
                      ? Theme.of(context).colorScheme.primary
                      : Colors.grey,
              fontWeight: isActive ? FontWeight.bold : FontWeight.normal,
            ),
          ),
        ],
      ),
    );
  }

  Widget _buildIcon() {
    if (isComplete) {
      return Icon(Icons.check_circle, color: Colors.green.shade700, size: 20);
    }
    if (isActive) {
      return const SizedBox(
        width: 20,
        height: 20,
        child: CircularProgressIndicator(strokeWidth: 2),
      );
    }
    return Icon(
      Icons.circle_outlined,
      color: Colors.grey.shade400,
      size: 20,
    );
  }
}
