import 'dart:io';

import '../core/setup.dart';

const _runKey = r'HKCU\Software\Microsoft\Windows\CurrentVersion\Run';
const _macLabel = 'io.github.norbert-k.tund.app';

/// Starts the app hidden in the tray at login. The service does not need this, it starts with the
/// computer by itself.
class Autostart {
  Future<bool> isOn() async {
    if (Platform.isWindows) return _reg(['query', _runKey, '/v', 'TunD']);
    return await _file()?.exists() ?? false;
  }

  /// Returns whether it worked.
  Future<bool> set(bool on) async {
    if (Platform.isWindows) {
      return _reg(
        on
            ? [
                'add', _runKey, '/v', 'TunD', '/t', 'REG_SZ', //
                '/d', '"${Platform.resolvedExecutable}" --hidden', '/f',
              ]
            : ['delete', _runKey, '/v', 'TunD', '/f'],
      );
    }
    final file = _file();
    if (file == null) return false;
    try {
      if (on) {
        await file.parent.create(recursive: true);
        await file.writeAsString(
          Platform.isMacOS
              ? macLaunchAgent(Platform.resolvedExecutable)
              : menuEntry(linuxAppFolder(), hidden: true),
        );
      } else if (await file.exists()) {
        await file.delete();
      }
      return true;
    } on FileSystemException {
      return false;
    }
  }

  Future<bool> _reg(List<String> args) async {
    final root = Platform.environment['SystemRoot'] ?? r'C:\Windows';
    try {
      final result = await Process.run('$root\\System32\\reg.exe', args);
      return result.exitCode == 0;
    } on ProcessException {
      return false;
    }
  }

  File? _file() {
    final home = Platform.environment['HOME'];
    if (home == null) return null;
    if (Platform.isMacOS) {
      return File('$home/Library/LaunchAgents/$_macLabel.plist');
    }
    final config = Platform.environment['XDG_CONFIG_HOME'] ?? '$home/.config';
    return File('$config/autostart/tund.desktop');
  }
}

String macLaunchAgent(String program) {
  final escaped = program.replaceAll('&', '&amp;').replaceAll('<', '&lt;');
  return '<?xml version="1.0" encoding="UTF-8"?>\n'
      '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" '
      '"http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n'
      '<plist version="1.0"><dict>\n'
      '<key>Label</key><string>$_macLabel</string>\n'
      '<key>ProgramArguments</key>'
      '<array><string>$escaped</string><string>--hidden</string></array>\n'
      '<key>RunAtLoad</key><true/>\n'
      '<key>LimitLoadToSessionType</key><string>Aqua</string>\n'
      '</dict></plist>\n';
}
