import 'dart:io';

class SetupException implements Exception {
  const SetupException(this.message);

  final String message;

  @override
  String toString() => message;
}

/// Installs or removes the background service. The system asks for permission itself.
class TundSetup {
  Future<void> install() async {
    await _run('install');
    if (Platform.isLinux) await addToMenu();
  }

  Future<void> uninstall() async {
    // The Windows installer has its own uninstaller, which also removes the app.
    final uninstaller = File('${tundCli().parent.path}\\unins000.exe');
    if (Platform.isWindows && uninstaller.existsSync()) {
      await Process.start('cmd', [
        '/c',
        'start',
        '',
        uninstaller.path,
      ], mode: ProcessStartMode.detached);
      return;
    }
    await _run('uninstall');
  }

  Future<void> _run(String command) async {
    final cli = tundCli();
    if (!cli.existsSync()) {
      throw SetupException(
        '${cli.uri.pathSegments.last} is missing. Keep all TunD files together.',
      );
    }
    final ProcessResult result;
    try {
      final (program, args) = setupCommand(cli.path, command);
      result = await Process.run(program, args);
    } on ProcessException {
      throw SetupException(
        'Run this in a terminal instead:\n'
        'sudo ${shellQuote(cli.path)} $command',
      );
    }
    if (result.exitCode != 0) {
      throw SetupException(
        Platform.isLinux
            ? 'Setup was cancelled or did not finish. On a Steam Deck, set a password first: '
                  'open Konsole and run passwd.'
            : 'Setup was cancelled or did not finish.',
      );
    }
  }
}

File tundCli() {
  final folder = File(Platform.resolvedExecutable).parent.path;
  final name = Platform.isWindows ? 'tund-cli.exe' : 'tund-cli';
  return File('$folder${Platform.pathSeparator}$name');
}

/// The command that shows the password or permission prompt of this system.
(String, List<String>) setupCommand(String cli, String command) {
  if (Platform.isWindows) return (cli, [command]); // tund-cli asks through UAC
  if (Platform.isMacOS) {
    return ('/usr/bin/osascript', ['-e', macSetupScript(cli, command)]);
  }
  return ('pkexec', [cli, command]);
}

String macSetupScript(String cli, String command) {
  final shell = '${shellQuote(cli)} $command';
  final escaped = shell.replaceAll(r'\', r'\\').replaceAll('"', r'\"');
  return 'do shell script "$escaped" with administrator privileges '
      'with prompt "TunD needs your permission to set up its virtual network card."';
}

String shellQuote(String value) => "'${value.replaceAll("'", r"'\''")}'";

/// Copies the app to the home folder, which system updates never touch, and adds it to the menu.
Future<void> addToMenu() async {
  final data = _linuxDataFolder();
  if (data == null) return;
  final target = '$data/TunD';
  final source = File(Platform.resolvedExecutable).parent.path;
  if (source != target) {
    // The old copy may still be open, so it is moved away instead of overwritten.
    const script =
        r'mkdir -p "$1" && rm -rf "$1/TunD.new" "$1/TunD.old" && '
        r'cp -r "$2" "$1/TunD.new" && '
        r'{ [ ! -e "$1/TunD" ] || mv "$1/TunD" "$1/TunD.old"; } && '
        r'mv "$1/TunD.new" "$1/TunD" && rm -rf "$1/TunD.old"';
    final result = await Process.run('/bin/sh', [
      '-c',
      script,
      'sh',
      data,
      source,
    ]);
    if (result.exitCode != 0) return; // the service works without a menu entry
  }
  try {
    final entry = File('$data/applications/tund.desktop');
    await entry.parent.create(recursive: true);
    await entry.writeAsString(menuEntry(target));
  } on FileSystemException {
    return;
  }
}

String? _linuxDataFolder() {
  final home = Platform.environment['HOME'];
  if (home == null) return null;
  return Platform.environment['XDG_DATA_HOME'] ?? '$home/.local/share';
}

/// The permanent copy if there is one, otherwise where the app runs from.
String linuxAppFolder() {
  final installed = '${_linuxDataFolder()}/TunD';
  return File('$installed/tund-gui').existsSync()
      ? installed
      : File(Platform.resolvedExecutable).parent.path;
}

String menuEntry(String folder, {bool hidden = false}) =>
    '[Desktop Entry]\n'
    'Type=Application\n'
    'Name=TunD\n'
    'Comment=LAN games over Tailscale\n'
    'Exec="$folder/tund-gui"${hidden ? ' --hidden' : ''}\n'
    'Icon=$folder/data/flutter_assets/assets/logo.png\n'
    'Categories=Network;Game;\n';
