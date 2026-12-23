import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/controller.dart';
import '../core/setup.dart';
import '../core/state.dart';
import '../theme.dart';
import '../widgets/friend_list.dart';
import '../widgets/layout.dart';
import '../widgets/status_card.dart';

class TundHomePage extends StatefulWidget {
  const TundHomePage({super.key, required this.controller});

  final TundController controller;

  @override
  State<TundHomePage> createState() => _TundHomePageState();
}

class _TundHomePageState extends State<TundHomePage> {
  TundController get controller => widget.controller;

  @override
  void initState() {
    super.initState();
    controller.start();
  }

  @override
  void dispose() {
    controller.dispose();
    super.dispose();
  }

  Future<void> copy(String address) async {
    await Clipboard.setData(ClipboardData(text: address));
    showMessage('Copied $address');
  }

  Future<void> run(Future<void> Function() action) async {
    try {
      await action();
    } on SetupException catch (error) {
      showMessage(error.message, color: TundColors.red);
    }
  }

  void showMessage(String message, {Color color = TundColors.blue}) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..clearSnackBars()
      ..showSnackBar(SnackBar(
        content: Text(message, style: const TextStyle(color: TundColors.text)),
        backgroundColor: Color.alphaBlend(
            color.withValues(alpha: 0.35), TundColors.field),
        behavior: SnackBarBehavior.floating,
      ));
  }

  Future<void> confirmUninstall() async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('Remove TunD?'),
        content: const Text(
            'This removes the background service from this computer. '
            'Tailscale is not changed.'),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: const Text('Cancel'),
          ),
          TextButton(
            onPressed: () => Navigator.of(context).pop(true),
            child: const Text('Remove'),
          ),
        ],
      ),
    );
    if (confirmed == true) await run(controller.uninstall);
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: TundShell(
        child: ListenableBuilder(
          listenable: controller,
          builder: (context, _) => Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              header(),
              const SizedBox(height: 20),
              TundStatusCard(state: controller.state, onCopy: copy),
              const SizedBox(height: 16),
              Expanded(child: body()),
            ],
          ),
        ),
      ),
    );
  }

  Widget header() {
    final state = controller.state;
    return Row(
      children: [
        ClipRRect(
          borderRadius: BorderRadius.circular(12),
          child: Image.asset('assets/logo.png',
              width: 44, height: 44, semanticLabel: 'TunD logo'),
        ),
        const SizedBox(width: 14),
        const Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text('TunD',
                  style: TextStyle(fontSize: 24, fontWeight: FontWeight.w700)),
              Text('LAN games over Tailscale',
                  style: TextStyle(color: TundColors.muted, fontSize: 13)),
            ],
          ),
        ),
        if (state.installed) ...[
          Semantics(
            label: 'TunD on or off',
            child: Switch(
              value: state.on,
              onChanged: controller.busy ? null : controller.setOn,
            ),
          ),
          PopupMenuButton<void>(
            tooltip: 'More',
            enabled: !controller.busy,
            itemBuilder: (context) => [
              PopupMenuItem(
                onTap: confirmUninstall,
                child: const Text('Remove TunD from this computer'),
              ),
            ],
          ),
        ],
      ],
    );
  }

  Widget body() {
    final state = controller.state;
    if (state.status == TundStatus.loading) return const SizedBox.shrink();
    if (!state.installed) {
      return Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          const Text(
            'TunD runs in the background and starts with your computer. '
            'You are asked for permission once.',
            style: TextStyle(color: TundColors.muted, height: 1.5),
          ),
          const SizedBox(height: 16),
          setupButton('Set up TunD'),
        ],
      );
    }
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        if (controller.updateAvailable) ...[
          setupButton('Update TunD'),
          const SizedBox(height: 16),
        ],
        Expanded(child: TundFriendList(friends: state.friends, onCopy: copy)),
        const SizedBox(height: 14),
        const Text(
          "When a friend shows up, open your game's LAN mode. "
          'You can close this window. TunD keeps running and starts with your computer.',
          textAlign: TextAlign.center,
          style: TextStyle(color: TundColors.muted, fontSize: 13, height: 1.5),
        ),
      ],
    );
  }

  Widget setupButton(String label) {
    return FilledButton(
      onPressed: controller.busy ? null : () => run(controller.install),
      style: FilledButton.styleFrom(
        minimumSize: const Size.fromHeight(50),
        backgroundColor: TundColors.blue,
        foregroundColor: TundColors.bg2,
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(14)),
      ),
      child: controller.busy
          ? const SizedBox.square(
              dimension: 20, child: CircularProgressIndicator(strokeWidth: 2))
          : Text(label, style: const TextStyle(fontWeight: FontWeight.w700)),
    );
  }
}
