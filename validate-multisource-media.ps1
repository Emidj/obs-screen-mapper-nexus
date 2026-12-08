param(
 [string]$ObsInstall='C:\Program Files\obs-studio',
 [string]$FFmpeg='C:\ffmpeg\bin\ffmpeg.exe'
)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$captures=Join-Path $root 'build-ui\captures'
$media=Join-Path $captures 'multisource-media'
New-Item -ItemType Directory -Force $media | Out-Null
# Fixture generation only; the Mapper never launches FFmpeg or another player.
foreach($index in 0..4){
 & $FFmpeg -hide_banner -loglevel error -y -f lavfi -i testsrc2=size=320x180:rate=30 -vf "hue=h=$($index*65)" -t 8 -an -c:v libx264 -pix_fmt yuv420p (Join-Path $media "video-$index.mp4")
 if($LASTEXITCODE){throw "Video fixture $index failed"}
}
$previousPath=$env:PATH;$previousQt=$env:QT_PLUGIN_PATH
try{
 $env:PATH="$ObsInstall\bin\64bit;$previousPath";$env:QT_PLUGIN_PATH="$ObsInstall\bin\64bit"
 & (Join-Path $root 'build-ui\Release\editor-test.exe') (Join-Path $root 'dist\obs-screen-mapper\bin\64bit\obs-screen-mapper.dll') (Join-Path $root 'dist\obs-screen-mapper\data') (Join-Path $ObsInstall 'data\libobs') $captures --multisource-media-only 2>&1 | Tee-Object (Join-Path $root 'build-ui\multisource-media-validation.log')
 if($LASTEXITCODE){throw 'Five-video integration failed'}
}finally{$env:PATH=$previousPath;$env:QT_PLUGIN_PATH=$previousQt}
