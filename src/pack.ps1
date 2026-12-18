$ErrorActionPreference='Stop'
$release="release"
New-Item -ItemType Directory -Path "$release\bin" -Force | Out-Null
$files=@("signature.bin","NearKey.exe","NearKeyProvider.dll","opencv_world4120.dll","msvcp140.dll","concrt140.dll","vcruntime140.dll","vcruntime140_1.dll","yunet.onnx","sface.onnx","YuNet-LICENSE.txt","SFace-LICENSE.txt","OpenCV-LICENSE.txt")
$entries=foreach($file in $files){
 Copy-Item -LiteralPath "bin\$file" -Destination "$release\bin"
 $hash=(Get-FileHash -LiteralPath "bin\$file").Hash
 " '$file'='$hash'"
}
$body=(Get-Content src/manage.ps1 -Raw -Encoding utf8).Replace('# PAYLOAD',($entries -join [Environment]::NewLine))
[IO.File]::WriteAllText((Join-Path (Get-Location) "$release\manage.ps1"),$body,[Text.UTF8Encoding]::new($true))
foreach($name in 'Install.cmd','Uninstall.cmd','Update.cmd'){
 (Get-Content "src\$name") | Set-Content "$release\$name" -Encoding ascii
}
Copy-Item -LiteralPath src/使用说明.md -Destination $release
powershell.exe -NoProfile -File .\release\manage.ps1 -Mode Verify
if($LASTEXITCODE -ne 0){throw 'Verification failed'}
