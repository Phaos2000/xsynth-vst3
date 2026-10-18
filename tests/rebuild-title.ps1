# Regenerate only the original project-owned fixed XSYNTH wordmark.
$ErrorActionPreference='Stop'
python (Join-Path $PSScriptRoot '../tools/GenerateTitle.py')
if($LASTEXITCODE){throw 'Title generation failed.'}
