# Installs the service with the real network driver on a throwaway Windows machine.
# Only Tailscale itself is pretend. Run by GitHub Actions, not meant for your own PC.
param([Parameter(Mandatory)][string]$Cli)
$ErrorActionPreference = 'Stop'

function Ask($command) {
    try {
        $client = [Net.Sockets.TcpClient]::new('127.0.0.1', 9910)
        $client.ReceiveTimeout = 5000
        $stream = $client.GetStream()
        $bytes = [Text.Encoding]::ASCII.GetBytes("tund 1 $command`n")
        $stream.Write($bytes, 0, $bytes.Length)
        return [IO.StreamReader]::new($stream).ReadToEnd() | ConvertFrom-Json
    } catch { return $null }
}

function Wait-For($status) {
    foreach ($i in 1..40) {
        $state = Ask status
        if ($state.status -eq $status) { return $state }
        Start-Sleep 1
    }
    $result = (Get-ScheduledTask TunD -ErrorAction SilentlyContinue | Get-ScheduledTaskInfo).LastTaskResult
    throw "wanted $status, got $($state | ConvertTo-Json -Compress), task result $result"
}

function Run-Tund($command) {
    & $Cli $command
    if ($LASTEXITCODE -ne 0) { throw "tund-cli $command failed with $LASTEXITCODE" }
}

$step = 'prepare'
try {
    $dir = "$env:ProgramFiles\Tailscale"
    New-Item -ItemType Directory $dir -Force | Out-Null
    & gcc -static -o "$dir\tailscale.exe" "$PSScriptRoot\fake_tailscale.c"
    if ($LASTEXITCODE -ne 0) { throw 'gcc failed' }
    # Not on the real network card: that would turn off DHCP and cut this machine off.
    $loopback = (Get-NetIPAddress -IPAddress 127.0.0.1).InterfaceIndex
    & netsh interface ipv4 add address "$loopback" 100.64.1.2 255.255.255.255
    Start-Sleep 4 # Windows checks a new address before programs may use it

    $step = 'install'
    Run-Tund install
    $state = Wait-For ready
    $address = Get-NetIPAddress -IPAddress 10.64.1.2
    $card = Get-NetIPInterface -InterfaceIndex $address.InterfaceIndex -AddressFamily IPv4
    $found = "address $($state.address)/$($address.PrefixLength), metric $($card.InterfaceMetric), MTU $($card.NlMtu)"
    Write-Output "::notice::$found"
    if ($found -ne 'address 10.64.1.2/10, metric 1, MTU 1248') { throw $found }

    $step = 'off and on'
    Ask off | Out-Null
    Wait-For off | Out-Null
    Ask on | Out-Null
    Wait-For ready | Out-Null

    $step = 'update'
    Run-Tund install
    Wait-For ready | Out-Null

    $step = 'uninstall'
    Run-Tund uninstall
    Start-Sleep 2
    if (Ask status) { throw 'still running' }
    if (Test-Path "$env:ProgramFiles\TunD") { throw 'files left behind' }
    if (Get-ScheduledTask TunD -ErrorAction SilentlyContinue) { throw 'task left behind' }
    Write-Output '::notice::install, off, on, update and uninstall work'
} catch {
    Write-Output "::error::$step`: $($_.Exception.Message -replace '\s+', ' ')"
    exit 1
}
