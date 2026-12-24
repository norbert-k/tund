import 'package:flutter/material.dart';

import '../theme.dart';

class TundShell extends StatelessWidget {
  const TundShell({super.key, required this.child});

  final Widget child;

  @override
  Widget build(BuildContext context) {
    return DecoratedBox(
      decoration: const BoxDecoration(
        gradient: LinearGradient(
          begin: Alignment.topLeft,
          end: Alignment.bottomRight,
          colors: [TundColors.bg, TundColors.bg2],
        ),
      ),
      child: SafeArea(
        child: Center(
          child: Padding(
            padding: const EdgeInsets.all(24),
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 560),
              child: child,
            ),
          ),
        ),
      ),
    );
  }
}

class TundPanel extends StatelessWidget {
  const TundPanel({
    super.key,
    required this.child,
    this.color = TundColors.border,
    this.padding = const EdgeInsets.all(16),
  });

  final Widget child;
  final Color color;
  final EdgeInsets padding;

  @override
  Widget build(BuildContext context) {
    final tinted = color != TundColors.border;
    return Container(
      padding: padding,
      decoration: BoxDecoration(
        color: tinted ? color.withValues(alpha: 0.10) : TundColors.card,
        borderRadius: BorderRadius.circular(18),
        border: Border.all(
          color: tinted ? color.withValues(alpha: 0.34) : TundColors.border,
        ),
      ),
      child: child,
    );
  }
}
