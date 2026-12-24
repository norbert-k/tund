import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/controller.dart';
import '../theme.dart';
import '../widgets/layout.dart';

Route<void> logPageRoute(TundController controller) => MaterialPageRoute(
  builder: (context) => TundLogPage(controller: controller),
);

/// The last messages of the background service, newest at the bottom.
class TundLogPage extends StatefulWidget {
  const TundLogPage({super.key, required this.controller});

  final TundController controller;

  @override
  State<TundLogPage> createState() => _TundLogPageState();
}

class _TundLogPageState extends State<TundLogPage> {
  late final Timer timer;
  List<String>? lines;
  bool copied = false;

  @override
  void initState() {
    super.initState();
    load();
    timer = Timer.periodic(const Duration(seconds: 2), (_) => load());
  }

  @override
  void dispose() {
    timer.cancel();
    super.dispose();
  }

  Future<void> load() async {
    final next = await widget.controller.readLog();
    if (mounted) setState(() => lines = next);
  }

  Future<void> copy() async {
    await Clipboard.setData(ClipboardData(text: lines?.join('\n') ?? ''));
    if (mounted) setState(() => copied = true);
  }

  @override
  Widget build(BuildContext context) {
    final lines = this.lines ?? const <String>[];
    return Scaffold(
      body: TundShell(
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                const BackButton(color: TundColors.text),
                const SizedBox(width: 8),
                const Expanded(
                  child: Text(
                    'Log',
                    style: TextStyle(fontSize: 22, fontWeight: FontWeight.w700),
                  ),
                ),
                TextButton.icon(
                  onPressed: lines.isEmpty ? null : copy,
                  icon: Icon(
                    copied ? Icons.check_rounded : Icons.copy_rounded,
                    size: 18,
                  ),
                  label: Text(copied ? 'Copied' : 'Copy all'),
                ),
              ],
            ),
            const SizedBox(height: 16),
            Expanded(
              child: TundPanel(
                child: this.lines == null
                    ? const SizedBox.expand()
                    : lines.isEmpty
                    ? const Center(
                        child: Text(
                          'Nothing here yet.',
                          style: TextStyle(color: TundColors.muted),
                        ),
                      )
                    : SelectionArea(
                        child: Align(
                          alignment: Alignment.topLeft,
                          child: ListView.builder(
                            reverse: true, // stays at the newest line
                            shrinkWrap: true,
                            itemCount: lines.length,
                            itemBuilder: (context, index) =>
                                _LogLine(lines[lines.length - 1 - index]),
                          ),
                        ),
                      ),
              ),
            ),
          ],
        ),
      ),
    );
  }
}

class _LogLine extends StatelessWidget {
  const _LogLine(this.line);

  final String line;

  @override
  Widget build(BuildContext context) {
    final color = line.contains(' ERROR ')
        ? TundColors.red
        : line.contains(' WARN ')
        ? TundColors.yellow
        : TundColors.muted;
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 2),
      child: Text(line, style: TextStyle(color: color, fontSize: 12.5)),
    );
  }
}
