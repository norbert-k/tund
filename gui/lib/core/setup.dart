import 'dart:io';

class SetupException implements Exception {
  const SetupException(this.message);

  final String message;

  @override
  String toString() => message;
}

/// Installs or removes the background service. The system asks for permission itself.
class TundSetup {
  Future<void> install() => _run('install');
  Future<void> uninstall() => _run('uninstall');

  Future<void> _run(String command) async {
    final cli = tundCli();
    if (!cli.existsSync()) {
      throw SetupException(
          '${cli.uri.pathSegments.last} is missing. Keep all TunD files together.');
    }
    final ProcessResult result;
    try {
      final (program, args) = setupCommand(cli.path, command);
      result = await Process.run(program, args);
    } on ProcessException {
      throw SetupException('Run this in a terminal instead:\n'
          'sudo ${shellQuote(cli.path)} $command');
    }
    if (result.exitCode != 0) {
      throw const SetupException('Setup was cancelled or did not finish.');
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
