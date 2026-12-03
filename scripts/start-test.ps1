param(
    [switch]$Standalone,
    [switch]$NoEditor,
    [string]$HostPath,
    [string]$VstPath,
    [string]$VstUid
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

. (Join-Path $PSScriptRoot 'common.ps1')

$repoRoot = Get-RepoRoot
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

# Prefer a JUCE host built from the same JUCE SDK as the plugin. The filtergraph
# class UID hashing changed in JUCE 8, so an old host may not resolve the plugin.
$juceRoot = Find-JuceRoot -RepoRoot $repoRoot
$hostCandidates = [System.Collections.Generic.List[string]]::new()

if (-not [string]::IsNullOrWhiteSpace($env:JUCE_AUDIOPLUGINHOST)) {
    $hostCandidates.Add($env:JUCE_AUDIOPLUGINHOST)
}

if ($null -ne $juceRoot) {
    $hostCandidates.Add((Join-Path $juceRoot 'extras\AudioPluginHost\Builds\VisualStudio2022\x64\Release\App\AudioPluginHost.exe'))
    $hostCandidates.Add((Join-Path $juceRoot 'extras\AudioPluginHost\Builds\VisualStudio2022\x64\Debug\App\AudioPluginHost.exe'))
    $hostCandidates.Add((Join-Path $juceRoot 'extras\AudioPluginHost\Builds\VisualStudio2019\x64\Release\App\AudioPluginHost.exe'))
    $hostCandidates.Add((Join-Path $juceRoot 'extras\AudioPluginHost\Builds\VisualStudio2019\x64\Debug\App\AudioPluginHost.exe'))
}

$hostCandidates.Add((Join-Path $repoRoot 'EchoMatrix\Install\AudioPluginHost.exe'))
$hostCandidates.Add((Join-Path $env:ProgramFiles 'JUCE\AudioPluginHost.exe'))
$hostCandidates.Add((Join-Path ${env:ProgramFiles(x86)} 'JUCE\AudioPluginHost.exe'))

if ([string]::IsNullOrWhiteSpace($HostPath)) {
    $HostPath = $hostCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}

if ([string]::IsNullOrWhiteSpace($HostPath) -or -not (Test-Path -LiteralPath $HostPath)) {
    throw "JUCE AudioPluginHost was not found. Pass -HostPath.`nChecked:`n$($hostCandidates -join "`n")"
}

function Get-Vst3ClassIds {
    param([string]$BundlePath)

    $moduleInfo = Join-Path $BundlePath 'Contents\Resources\moduleinfo.json'
    if (-not (Test-Path -LiteralPath $moduleInfo)) { return $null }

    $text = Get-Content -LiteralPath $moduleInfo -Raw
    $cidMatches = [regex]::Matches($text, '"CID"\s*:\s*"([0-9A-Fa-f]{32})"[\s\S]*?"Category"\s*:\s*"([^"]+)"')

    $cid = $null
    foreach ($cidMatch in $cidMatches) {
        if ($cidMatch.Groups[2].Value -eq 'Audio Module Class') {
            $cid = $cidMatch.Groups[1].Value
            break
        }
    }

    if ($null -eq $cid) { return $null }

    # VST3 on Windows parses the CID as a COM GUID. Recreate the same TUID
    # bytes that VST3::UID::fromString(cid, comFormat: true) produces.
    $data1 = [Convert]::ToUInt32($cid.Substring(0, 8), 16)
    $data2 = [Convert]::ToUInt16($cid.Substring(8, 4), 16)
    $data3 = [Convert]::ToUInt16($cid.Substring(12, 4), 16)

    $bytes = [byte[]]::new(16)
    $bytes[0] = [byte]($data1 -band 0xFF)
    $bytes[1] = [byte](($data1 -shr 8) -band 0xFF)
    $bytes[2] = [byte](($data1 -shr 16) -band 0xFF)
    $bytes[3] = [byte](($data1 -shr 24) -band 0xFF)
    $bytes[4] = [byte]($data2 -band 0xFF)
    $bytes[5] = [byte](($data2 -shr 8) -band 0xFF)
    $bytes[6] = [byte]($data3 -band 0xFF)
    $bytes[7] = [byte](($data3 -shr 8) -band 0xFF)
    for ($i = 0; $i -lt 8; $i++) {
        $bytes[8 + $i] = [Convert]::ToByte($cid.Substring(16 + ($i * 2), 2), 16)
    }

    # JUCE 8 writes both IDs into a plugin description:
    #   uid      = deprecatedUid = hash of the raw COM TUID bytes
    #   uniqueId                = hash of the FUID's four COM-compatible words
    # See juce_VST3PluginFormat.cpp: getNormalisedTUID/getHashForRange.
    $deprecatedValue = [uint32]0
    foreach ($byte in $bytes) {
        $deprecatedValue = [uint32]((([uint64]$deprecatedValue * 31 + $byte) % 4294967296))
    }

    $words = @(
        ([uint32]$data1),
        (([uint32]$bytes[5] -shl 24) -bor ([uint32]$bytes[4] -shl 16) -bor ([uint32]$bytes[7] -shl 8) -bor [uint32]$bytes[6]),
        (([uint32]$bytes[8] -shl 24) -bor ([uint32]$bytes[9] -shl 16) -bor ([uint32]$bytes[10] -shl 8) -bor [uint32]$bytes[11]),
        (([uint32]$bytes[12] -shl 24) -bor ([uint32]$bytes[13] -shl 16) -bor ([uint32]$bytes[14] -shl 8) -bor [uint32]$bytes[15])
    )

    $uniqueValue = [uint32]0
    foreach ($word in $words) {
        $uniqueValue = [uint32]((([uint64]$uniqueValue * 31 + $word) % 4294967296))
    }

    return [pscustomobject]@{
        UniqueId      = ('{0:x}' -f $uniqueValue)
        DeprecatedUid = ('{0:x}' -f $deprecatedValue)
    }
}

if (-not [string]::IsNullOrWhiteSpace($VstUid)) {
    # A manual override applies to both description fields.
    $vstIds = [pscustomobject]@{ UniqueId = $VstUid; DeprecatedUid = $VstUid }
} else {
    $vstIds = Get-Vst3ClassIds -BundlePath $VstPath
    if ($null -eq $vstIds) {
        # Fallback for older bundles without moduleinfo.json. Override with
        # -VstUid if the host cannot resolve it.
        $vstIds = [pscustomobject]@{ UniqueId = 'e94b6a03'; DeprecatedUid = 'e94b6a03' }
    }
}

$vstXml = [System.Security.SecurityElement]::Escape($VstPath)
$openEditor = if ($NoEditor) { '0' } else { '1' }

$vstFileInfo = Get-Item -LiteralPath $VstPath
$vstFileTime = '{0:x}' -f ([DateTimeOffset]::new($vstFileInfo.LastWriteTimeUtc).ToUnixTimeMilliseconds())
$vstInfoTime = '{0:x}' -f ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds())

$filterGraph = @"
<?xml version="1.0" encoding="UTF-8"?>

<FILTERGRAPH>
  <FILTER uid="1" x="0.5" y="0.12">
    <PLUGIN name="Audio Input" descriptiveName="" format="Internal" category="I/O devices"
            manufacturer="JUCE" version="1.0" file="" uniqueId="246006c0" uid="246006c0" isInstrument="0"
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
            category="Fx|Delay|Reverb" manufacturer="ImprovOid" version="2.0.0"
            file="$vstXml" uniqueId="$($vstIds.UniqueId)" uid="$($vstIds.DeprecatedUid)" isInstrument="0"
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
            manufacturer="JUCE" version="1.0" file="" uniqueId="724248cb" uid="724248cb" isInstrument="0"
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
Write-Host "  UID:   unique=$($vstIds.UniqueId) deprecated=$($vstIds.DeprecatedUid)"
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
