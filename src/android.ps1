$ErrorActionPreference="Stop"
$Sdk="$env:USERPROFILE\AppData\Local\Android\Sdk"
$bt="$Sdk\build-tools\36.0.0"
$android="$Sdk\platforms\android-36\android.jar"
$env:JAVA_HOME="$env:USERPROFILE\.gradle\jdks\eclipse_adoptium-21-amd64-windows.2"
$env:Path="$env:JAVA_HOME\bin;$env:Path"
function Assert-BuildSuccess { if($LASTEXITCODE -ne 0){throw "Failed with $LASTEXITCODE"} }
New-Item -ItemType Directory -Force classes,dex | Out-Null
& "$bt\aapt2.exe" compile --dir src/android/res -o assets.zip
Assert-BuildSuccess
& "$bt\aapt2.exe" link -o base.apk --manifest src/android/AndroidManifest.xml -I $android assets.zip
Assert-BuildSuccess
javac -source 8 -target 8 -encoding UTF-8 -bootclasspath "$android;$bt\core-lambda-stubs.jar" -d classes src/android/Restore.java src/android/Main.java src/android/Link.java src/android/Wire.java
Assert-BuildSuccess
jar cf code.jar -C classes .
& "$bt\d8.bat" --min-api 28 --lib $android --output dex code.jar
Assert-BuildSuccess
jar uf base.apk -C dex classes.dex
Assert-BuildSuccess
& "$bt\zipalign.exe" -f 4 base.apk aligned.apk
Assert-BuildSuccess

# Keep the local signing identity across builds. Never include signing materials in releases.
$keydir=Join-Path (Get-Location) 'private-android'
New-Item -ItemType Directory -Force $keydir | Out-Null
$keyfile=Join-Path $keydir 'NearKey-release.p12'
$passfile=Join-Path $keydir 'NearKey-user.dpapi'
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
if((Test-Path -LiteralPath $keyfile) -ne (Test-Path -LiteralPath $passfile)){throw 'Incomplete signing identity; restore both files before building.'}
try{
 if(Test-Path -LiteralPath $passfile){
  $bytes=[Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($passfile),$null,$scope)
 }else{
  $bytes=[Security.Cryptography.RandomNumberGenerator]::GetBytes(36)
  [IO.File]::WriteAllBytes($passfile,[Security.Cryptography.ProtectedData]::Protect($bytes,$null,$scope))
 }
 $env:NKPass=[Convert]::ToBase64String($bytes)
 if(-not (Test-Path -LiteralPath $keyfile)){
  keytool -genkeypair -keystore $keyfile -storepass:env NKPass -keyalg RSA -keysize 3072 -alias nearkey -validity 10000 -dname "CN=NearKey Personal Release"
  Assert-BuildSuccess
 }
 & "$bt\apksigner.bat" sign --ks $keyfile --ks-pass env:NKPass --out NearKey.apk aligned.apk
 Assert-BuildSuccess
}finally{
 $env:NKPass=$null
 if($bytes){[Array]::Clear($bytes,0,$bytes.Length)}
}
& "$bt\apksigner.bat" verify --verbose --print-certs NearKey.apk
Assert-BuildSuccess
& "$bt\aapt.exe" dump badging NearKey.apk | Select-Object -First 14
