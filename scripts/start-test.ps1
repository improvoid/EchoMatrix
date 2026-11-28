param(
    [switch]$Standalone,
    [switch]$NoEditor,
    [string]$HostPath,
    [string]$VstPath
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repoRoot = Split-Path -Parent $PSScriptRoot
$vstCandidates = @(
    (Join-Path $env:CommonProgramFiles 'VST3\ImprovOid\echomatrix.vst3'),
    (Join-Path $repoRoot 'EchoMatrix\Builds\VisualStudio2019\x64\Release\VST3\echomatrix.vst3'),
    (Join-Path $repoRoot 'EchoMatrix\Builds\VisualStudio2019\x64\Debug\VST3\echomatrix.vst3'),
    (Join-Path $repoRoot 'EchoMatrix\Install\Win10\echomatrix.vst3')
)

if ([string]::IsNullOrWhiteSpace($VstPath)) {
    # Use the newest available binary. This lets the script test a fresh build
    # even when a DAW has the installed copy loaded (and therefore locked).
    $VstPath = $vstCandidates |
        Where-Object { Test-Path -LiteralPath $_ } |
        ForEach-Object { Get-Item -LiteralPath $_ } |
        Sort-Object LastWriteTime -Descending |
        Select-Object -First 1 -ExpandProperty FullName
}

if ([string]::IsNullOrWhiteSpace($VstPath) -or -not (Test-Path -LiteralPath $VstPath)) {
    throw "EchoMatrix VST3 was not found. Build it or pass -VstPath.`nChecked:`n$($vstCandidates -join "`n")"
}

$standaloneCandidates = @(
    (Join-Path $repoRoot 'EchoMatrix\Builds\VisualStudio2019\x64\Release\Standalone Plugin\echomatrix.exe'),
    (Join-Path $repoRoot 'EchoMatrix\Builds\VisualStudio2019\x64\Debug\Standalone Plugin\echomatrix.exe')
)

if ($Standalone) {
    $standalonePath = $standaloneCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if ([string]::IsNullOrWhiteSpace($standalonePath)) {
        throw "EchoMatrix standalone was not found. Build the Standalone Plugin target first."
    }

    Write-Host "Launching EchoMatrix standalone..."
    Write-Host "  $standalonePath"
    Start-Process -FilePath $standalonePath | Out-Null
    exit 0
}

$hostCandidates = @(
    'C:\Projects_Audio\JUCE_6\extras\AudioPluginHost\Builds\VisualStudio2019\x64\Release\App\AudioPluginHost.exe',
    'C:\Apps\JUCE\AudioPluginHost.exe',
    (Join-Path $repoRoot 'EchoMatrix\Install\AudioPluginHost.exe'),
    (Join-Path ${env:ProgramFiles} 'JUCE\AudioPluginHost.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'JUCE\AudioPluginHost.exe')
)

if ([string]::IsNullOrWhiteSpace($HostPath)) {
    $HostPath = $hostCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}

if ([string]::IsNullOrWhiteSpace($HostPath) -or -not (Test-Path -LiteralPath $HostPath)) {
    throw "JUCE AudioPluginHost was not found. Pass -HostPath.`nChecked:`n$($hostCandidates -join "`n")"
}

$vstXml = [System.Security.SecurityElement]::Escape($VstPath)
$openEditor = if ($NoEditor) { '0' } else { '1' }

# VST3 class UID used by JUCE 6's VST3 host. This is the hash of the VST3 class
# ID and remains stable for a given plugin code/manufacturer pair. (JUCE 8's
# identifier hash is different, so pluginval's suffix is not used here.)
$vstUid = 'e94b6a03'

$vstFileInfo = Get-Item -LiteralPath $VstPath
$vstFileTime = '{0:x}' -f ([DateTimeOffset]::new($vstFileInfo.LastWriteTimeUtc).ToUnixTimeMilliseconds())
$vstInfoTime = '{0:x}' -f ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())

$filterGraph = @"
<?xml version="1.0" encoding="UTF-8"?>

<FILTERGRAPH>
  <FILTER uid="1" x="0.5" y="0.12">
    <PLUGIN name="Audio Input" descriptiveName="" format="Internal" category="I/O devices"
            manufacturer="JUCE" version="1.0" file="" uid="246006c0" isInstrument="0"
            fileTime="0" infoUpdateTime="0" numInputs="0" numOutputs="2"
            isShell="0"/>
    <STATE>0.</STATE>
    <LAYOUT>
      <INPUTS>
        <BUS index="0" layout="disabled"/>
      </INPUTS>
      <OUTPUTS>
        <BUS index="0" layout="L R"/>
      </OUTPUTS>
    </LAYOUT>
  </FILTER>

  <FILTER uid="2" x="0.5" y="0.5"
          uiLastX_Normal="420" uiLastY_Normal="140" uiopen_Normal="$openEditor">
    <PLUGIN name="EchoMatrix" descriptiveName="EchoMatrix" format="VST3"
            category="Fx|Delay|Reverb" manufacturer="ImprovOid" version="1.0.0"
            file="$vstXml" uid="$vstUid" isInstrument="0"
            fileTime="$vstFileTime" infoUpdateTime="$vstInfoTime" numInputs="2" numOutputs="2"
            isShell="0"/>
    <LAYOUT>
      <INPUTS>
        <BUS index="0" layout="L R"/>
      </INPUTS>
      <OUTPUTS>
        <BUS index="0" layout="L R"/>
      </OUTPUTS>
    </LAYOUT>
  </FILTER>

  <FILTER uid="3" x="0.5" y="0.88">
    <PLUGIN name="Audio Output" descriptiveName="" format="Internal" category="I/O devices"
            manufacturer="JUCE" version="1.0" file="" uid="724248cb" isInstrument="0"
            fileTime="0" infoUpdateTime="0" numInputs="2" numOutputs="0"
            isShell="0"/>
    <STATE>0.</STATE>
    <LAYOUT>
      <INPUTS>
        <BUS index="0" layout="L R"/>
      </INPUTS>
      <OUTPUTS>
        <BUS index="0" layout="disabled"/>
      </OUTPUTS>
    </LAYOUT>
  </FILTER>

  <CONNECTION srcFilter="1" srcChannel="0" dstFilter="2" dstChannel="0"/>
  <CONNECTION srcFilter="1" srcChannel="1" dstFilter="2" dstChannel="1"/>
  <CONNECTION srcFilter="2" srcChannel="0" dstFilter="3" dstChannel="0"/>
  <CONNECTION srcFilter="2" srcChannel="1" dstFilter="3" dstChannel="1"/>
</FILTERGRAPH>
"@

$graphPath = Join-Path ([System.IO.Path]::GetTempPath()) 'EchoMatrix-test.filtergraph'
Set-Content -LiteralPath $graphPath -Value $filterGraph -Encoding UTF8

Write-Host "Launching EchoMatrix VST3 test graph..."
Write-Host "  Host:  $HostPath"
Write-Host "  VST3:  $VstPath"
Write-Host "  Graph: $graphPath"
if (-not $NoEditor) {
    Write-Host "  The EchoMatrix editor should open automatically."
}

Start-Process -FilePath $HostPath -ArgumentList @($graphPath) | Out-Null

Write-Host ""
Write-Host "AudioPluginHost is starting. Load a source into the Audio Input node and play;"
Write-Host "the EchoMatrix node is already wired between Audio Input and Audio Output."
Write-Host "Use the preset bar in the plugin editor to load Simple Stereo Delay, Ping Pong,"
Write-Host "or Chorus Into Delay, then press Play in AudioPluginHost."
