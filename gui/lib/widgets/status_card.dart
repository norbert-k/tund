import 'package:flutter/material.dart';

import '../core/state.dart';
import '../theme.dart';
import 'layout.dart';

class TundStatusCard extends StatelessWidget {
  const TundStatusCard({super.key, required this.state, required this.onCopy});

  final TundState state;
  final ValueChanged<String> onCopy;

  @override
  Widget build(BuildContext context) {
    final color = statusColor(state.status);
    return TundPanel(
      color: color,
      child: Row(
        children: [
          Icon(statusIcon(state.status), color: color, size: 28),
          const SizedBox(width: 14),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  state.status.label,
                  style: TextStyle(
                    color: color,
                    fontSize: 18,
                    fontWeight: FontWeight.w700,
                  ),
                ),
                const SizedBox(height: 2),
                Text(
                  state.description,
                  style: const TextStyle(color: TundColors.muted, height: 1.35),
                ),
              ],
            ),
          ),
          if (state.status == TundStatus.ready)
            IconButton(
              tooltip: 'Copy my address',
              onPressed: () => onCopy(state.address),
              icon: const Icon(Icons.copy_rounded, size: 18),
              color: TundColors.muted,
            ),
        ],
      ),
    );
  }
}

Color statusColor(TundStatus status) => switch (status) {
  TundStatus.ready => TundColors.green,
  TundStatus.waiting => TundColors.yellow,
  TundStatus.failed => TundColors.red,
  TundStatus.notInstalled => TundColors.blue2,
  TundStatus.loading || TundStatus.off => TundColors.muted,
};

IconData statusIcon(TundStatus status) => switch (status) {
  TundStatus.ready => Icons.sports_esports_rounded,
  TundStatus.waiting => Icons.hourglass_top_rounded,
  TundStatus.failed => Icons.error_outline_rounded,
  TundStatus.notInstalled => Icons.download_rounded,
  TundStatus.loading => Icons.sync_rounded,
  TundStatus.off => Icons.power_settings_new_rounded,
};
