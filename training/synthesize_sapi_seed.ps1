param([Parameter(Mandatory)][string]$Manifest,[Parameter(Mandatory)][string]$Output)
$ErrorActionPreference='Stop'
$spec=Get-Content -LiteralPath $Manifest -Encoding utf8 -Raw | ConvertFrom-Json
$category=New-Object -ComObject SAPI.SpObjectTokenCategory
$category.SetId('HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Speech_OneCore\Voices',$false)
$tokens=$category.EnumerateTokens('Language=804','')
for($index=0;$index -lt $tokens.Count;$index++){
    $token=$tokens.Item($index)
    $folder=Join-Path $Output "sapi-$index"
    New-Item -Path $folder -ItemType Directory -Force | Out-Null
    $voice=New-Object -ComObject SAPI.SpVoice
    $voice.Voice=$token
    for($j=0;$j -lt $spec.Count;$j++){
        $entry=$spec[$j]
        $voice.Rate=[int]$entry[2]
        $stream=New-Object -ComObject SAPI.SpFileStream
        $stream.Format.Type=18
        $path=Join-Path $folder ('{0}-{1:D2}.wav' -f $entry[0],$j)
        $stream.Open($path,3,$false)
        try {
            $voice.AudioOutputStream=$stream
            [void]$voice.Speak($entry[1],0)
        } finally {
            $stream.Close()
        }
    }
    Write-Output "$($token.GetDescription()) $($spec.Count) clips"
}