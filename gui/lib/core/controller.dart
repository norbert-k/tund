import 'dart:async';

import 'package:flutter/foundation.dart';

import 'service.dart';
import 'setup.dart';
import 'state.dart';

/// The version of the service that this app brings along. Same as src/app/version.h.
const bundledVersion = '3.2';

class TundController extends ChangeNotifier {
  TundController({TundService? service, TundSetup? setup})
      : _service = service ?? TundService(),
        _setup = setup ?? TundSetup();

  static const _setupAttempts = 60;

  final TundService _service;
  final TundSetup _setup;
  Timer? _timer;
  bool _disposed = false;
  bool _asking = false;

  TundState state = const TundState(status: TundStatus.loading);

  /// True while something the user asked for is still going on.
  bool busy = false;

  bool get updateAvailable =>
      state.installed && state.version != bundledVersion;

  void start() {
    refresh();
    _timer = Timer.periodic(const Duration(seconds: 1), (_) => refresh());
  }

  @override
  void dispose() {
    _disposed = true;
    _timer?.cancel();
    super.dispose();
  }

  Future<void> refresh() async {
    if (_asking || _disposed) return;
    _asking = true;
    final next = await _service.status();
    _asking = false;
    _show(next ?? const TundState(status: TundStatus.notInstalled));
  }

  Future<void> setOn(bool on) => _whileBusy(() async {
        final next = await _service.setOn(on);
        if (next != null) _show(next);
      });

  Future<List<String>> readLog() async => await _service.log() ?? const [];

  /// Also updates a service that is already there.
  Future<void> install() => _whileBusy(() async {
        await _setup.install();
        // On Windows the permission prompt outlives the command, so wait for the result.
        for (var i = 0; i < _setupAttempts && !_disposed; i++) {
          await refresh();
          if (state.installed && !updateAvailable) return;
          await Future<void>.delayed(const Duration(seconds: 1));
        }
        throw const SetupException('TunD was not set up. Try again.');
      });

  Future<void> uninstall() => _whileBusy(_setup.uninstall);

  Future<void> _whileBusy(Future<void> Function() action) async {
    if (busy) return;
    busy = true;
    notifyListeners();
    try {
      await action();
    } finally {
      busy = false;
      if (!_disposed) notifyListeners();
    }
  }

  void _show(TundState next) {
    if (_disposed) return;
    state = next;
    notifyListeners();
  }
}
