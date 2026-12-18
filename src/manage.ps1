param([ValidateSet('Install','Remove','Verify','Update')][string]$Mode='Install')
$ErrorActionPreference='Stop'
$guid='{E7613F5E-C814-42B4-8207-2ED932F64519}'
$root=Join-Path ([Environment]::GetFolderPath('ProgramFiles')) 'NearKeyPC'
$exe=Join-Path $root 'NearKey.exe'
$cfg='HKLM:\SOFTWARE\NearKeyPC'
$cls="HKLM:\SOFTWARE\Classes\CLSID\$guid"
$cp="HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Authentication\Credential Providers\$guid"
$shortcut=Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'NearKey PC.lnk'
$service='NearKeyPC'
$hashes=@{
# PAYLOAD
}
function Test-PayloadFiles([string]$Folder){
 if($hashes.Count -lt 8){throw '缺少完整校验清单。'}
 foreach($file in $hashes.Keys){
  $p=Join-Path $Folder $file
  if((Get-FileHash -Algorithm SHA256 -LiteralPath $p).Hash -ne $hashes[$file]){throw "文件校验失败 $file"}
 }
}
function Get-NearKeyRegistryAccess([Microsoft.Win32.RegistryKey]$Key){
 if($null -eq $Key){throw '无法打开注册表项。'}
 # Read through the handle. Windows PowerShell 5.1 may resolve a registry
 # provider path as a filesystem path when Get-Acl uses -LiteralPath.
 return $Key.GetAccessControl([System.Security.AccessControl.AccessControlSections]::Access)
}
if($Mode -eq 'Verify'){
 Test-PayloadFiles (Join-Path $PSScriptRoot 'bin')
 $probe=[Microsoft.Win32.Registry]::LocalMachine.OpenSubKey('SOFTWARE\Microsoft',$false)
 try{
  $rights=Get-NearKeyRegistryAccess $probe
  if($rights -isnot [System.Security.AccessControl.RegistrySecurity]){throw '无法读取注册表权限。'}
 }finally{if($probe){$probe.Dispose()}}
 Write-Host '文件完整性和注册表权限读取测试通过。'
 exit 0
}
if(-not [Environment]::Is64BitProcess){throw '请在 64 位 Windows PowerShell 中运行。'}
if(-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){
 $process=Start-Process -FilePath "$PSHOME\powershell.exe" -ArgumentList "-NoProfile -File `"$PSCommandPath`" -Mode $Mode" -Verb RunAs -Wait -PassThru
 exit $process.ExitCode
}
function Update-NearKeyApplication {
 $src=Join-Path $PSScriptRoot 'bin'
 Test-PayloadFiles $src
 $oldHash='DC1B30A884AE4E24706787007B59127F96532CAFD5E72429A48B66425E089D61'
 $newHash=$hashes['NearKey.exe']
 $v02Hash='D906C6B174B845174C1A1636971A018BB21A7D9AACB4626DA2ED487E7C07F486'
 $dll=Join-Path $root 'NearKeyProvider.dll'
 $v03Hash='4D55E031DF07DBE187B674806935D03AF47304FC79D4F06DDCCE50E6F49B4D4C'
 $v03DLL='A9E4208538F9A81296C4B0184EA1DCEF8E412498F5FF9BB4BB3612C68AC631EA'
 $oldDLL='32654845616E28C11E9F0514D891B2F04C38EFF77B5BE2F61783049DE6F2CA22'
 $newDLL=$hashes['NearKeyProvider.dll']
 if(-not (Test-Path -LiteralPath $exe -PathType Leaf)){throw '未找到已安装的近钥。首次安装请用 Install.cmd。'}
 foreach($path in @($root,$exe,$dll)){
  if((Get-Item -LiteralPath $path).Attributes -band [IO.FileAttributes]::ReparsePoint){throw '安装路径异常，未更新。'}
 }
 $installed=(Get-FileHash -LiteralPath $exe).Hash
 $installedDLL=(Get-FileHash -LiteralPath $dll).Hash
 if($installed -notin @($oldHash,$v02Hash,$v03Hash,$newHash) -or $installedDLL -notin @($oldDLL,$v03DLL,$newDLL)){throw '已安装版本与这个更新不匹配，未修改。'}
 foreach($file in $hashes.Keys){
  if($file -notin @('NearKey.exe','NearKeyProvider.dll') -and (Get-FileHash -LiteralPath (Join-Path $root $file)).Hash -ne $hashes[$file]){
   throw "现有安装文件不匹配，未更新 $file"
  }
 }
 $image=(Get-ItemProperty -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Services\NearKeyPC' -Name ImagePath).ImagePath
 if($image -ne ('"'+$exe+'" /service')){throw '服务路径不符合预期，未更新。'}
 if(Get-Process -Name NearKey -ErrorAction SilentlyContinue | Where-Object {$_.SessionId -ne 0}){
  throw '请先关闭近钥设置窗口，再双击 Update.cmd。'
 }
 if($installed -eq $newHash -and $installedDLL -eq $newDLL){Write-Host '当前已是更新版本。';return}
 $tag=[guid]::NewGuid().ToString('N')
 $stage=Join-Path $root ("NearKey-$tag.tmp")
 $backup=Join-Path $root ("NearKey-$tag.bak")
 $stageDLL=Join-Path $root ("Provider-$tag.tmp")
 $backupDLL=Join-Path $root ("Provider-$tag.bak")
 $changedDLL=$false
 $wasRunning=(Get-Service -Name $service).Status -eq 'Running'
 $changed=$false
 try{
  [IO.File]::Copy((Join-Path $src 'NearKey.exe'),$stage,$false)
  if((Get-FileHash -LiteralPath $stage).Hash -ne $newHash){throw '新文件校验失败。'}
  [IO.File]::Copy((Join-Path $src 'NearKeyProvider.dll'),$stageDLL,$false)
  if((Get-FileHash -LiteralPath $stageDLL).Hash -ne $newDLL){throw '登录组件校验失败。'}
  if($wasRunning){Stop-Service -Name $service -ErrorAction Stop}
  [IO.File]::Replace($stage,$exe,$backup)
  $changed=$true
  if((Get-FileHash -LiteralPath $exe).Hash -ne $newHash){throw '更新文件校验失败。'}
  $test=Start-Process -FilePath $exe -ArgumentList '/selftest' -WorkingDirectory $root -WindowStyle Hidden -PassThru
  if(-not $test.WaitForExit(30000)){throw '自检等待超时。'}
  if($test.ExitCode -ne 0){throw "程序自检失败 $($test.ExitCode)"}
  [IO.File]::Replace($stageDLL,$dll,$backupDLL)
  $changedDLL=$true
  if((Get-FileHash -LiteralPath $dll).Hash -ne $newDLL){throw '登录组件更新后校验失败。'}
  if($wasRunning){
   Start-Service -Name $service -ErrorAction Stop
   Start-Sleep -Milliseconds 800
   if((Get-Service -Name $service).Status -ne 'Running'){throw '更新后服务未正常启动。'}
  }
 }catch{
  $err=$_
  if($changedDLL){[IO.File]::Replace($backupDLL,$dll,$stageDLL)}
  if($changed){
   if((Get-Service -Name $service).Status -ne 'Stopped'){Stop-Service -Name $service}
   [IO.File]::Replace($backup,$exe,$stage)
  }
  if($wasRunning -and (Get-Service -Name $service).Status -eq 'Stopped'){Start-Service -Name $service}
  throw $err
 }finally{
  if([IO.File]::Exists($stage)){[IO.File]::Delete($stage)}
  if([IO.File]::Exists($stageDLL)){[IO.File]::Delete($stageDLL)}
 }
 if([IO.File]::Exists($backup)){[IO.File]::Delete($backup)}
 if([IO.File]::Exists($backupDLL)){[IO.File]::Delete($backupDLL)}
 Write-Host '已更新近钥。保留原绑定，按 Win + L 锁屏后可在近钥界面按 Enter。'
}
function Remove-NearKeyComponents {
 foreach($path in @($cp,$cls)){
  if(Test-Path -LiteralPath $path){Remove-Item -LiteralPath $path -Recurse -Force}
 }
 $svc=Get-Service -Name $service -ErrorAction SilentlyContinue
 if($svc){
  if($svc.Status -ne 'Stopped'){Stop-Service -Name $service -ErrorAction Stop}
  $svc.Dispose()
  & "$env:SystemRoot\System32\sc.exe" delete NearKeyPC
  if($LASTEXITCODE -ne 0){throw '服务删除失败。请重新启动后重试卸载。'}
 }
 if(Test-Path -LiteralPath $cfg){Remove-Item -LiteralPath $cfg -Recurse -Force}
 if(Test-Path -LiteralPath $shortcut){Remove-Item -LiteralPath $shortcut -Force}
 if(Test-Path -LiteralPath $root){
  $item=Get-Item -LiteralPath $root
  if(($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.FullName -ne $root){throw '程序目录异常，请检查。'}
  foreach($name in $hashes.Keys){
   $target=Join-Path $root $name
   if(Test-Path -LiteralPath $target -PathType Leaf){
    try{ Remove-Item -LiteralPath $target -Force }catch{Write-Warning "文件正在使用，重启后请再次运行卸载 $name"}
   }
  }
  if(-not (Get-ChildItem -LiteralPath $root -Force)){[IO.Directory]::Delete($root)}
 }
}
try{
 if($Mode -eq 'Update'){
  Update-NearKeyApplication
  Start-Process -FilePath $exe -WorkingDirectory $root
 }elseif($Mode -eq 'Remove'){
  Remove-NearKeyComponents
  Write-Host '已移除近钥登录选项、服务和本机绑定资料。手机端可单独卸载。'
 }else{
  if([Environment]::GetEnvironmentVariable('PROCESSOR_ARCHITECTURE','Machine') -ne 'AMD64'){throw '仅支持 x64 Windows。'}
  foreach($p in @($root,$cfg,$cp,$cls,$shortcut,'HKLM:\SYSTEM\CurrentControlSet\Services\NearKeyPC')){
   if(Test-Path -LiteralPath $p){throw '发现已有文件或配置。请先卸载旧版，重启后再安装。'}
  }
  $src=Join-Path $PSScriptRoot 'bin'
  Test-PayloadFiles $src
  New-Item -ItemType Directory -Path $root -ErrorAction Stop | Out-Null
  try{
   foreach($file in $hashes.Keys){Copy-Item -LiteralPath (Join-Path $src $file) -Destination $root}
   Test-PayloadFiles $root
   $acl=New-Object System.Security.AccessControl.RegistrySecurity
   $acl.SetSecurityDescriptorSddlForm('D:P(A;CI;KA;;;SY)(A;CI;KA;;;BA)')
   $k=[Microsoft.Win32.Registry]::LocalMachine.CreateSubKey('SOFTWARE\NearKeyPC',[Microsoft.Win32.RegistryKeyPermissionCheck]::ReadWriteSubTree,$acl)
   try{
    $actual=Get-NearKeyRegistryAccess $k
    if(-not $actual.AreAccessRulesProtected){throw '配置权限保护失败。'}
   }finally{if($k){$k.Dispose()}}
   New-Service -Name $service -DisplayName 'NearKey PC' -BinaryPathName ('"'+$exe+'" /service') -StartupType Automatic | Out-Null
   Start-Service -Name $service
   $timeout=[Diagnostics.Stopwatch]::StartNew()
   while($timeout.Elapsed.TotalSeconds -lt 10 -and -not (Test-Path -LiteralPath "$cfg\Live")){
    Start-Sleep -Milliseconds 250
   }
   if((Get-Service -Name $service).Status -ne 'Running' -or -not (Test-Path -LiteralPath "$cfg\Live")){throw '服务未成功启动。'}
   New-Item -Path $cls | Out-Null
   New-Item -Path "$cls\InprocServer32" | Out-Null
   Set-Item -LiteralPath "$cls\InprocServer32" -Value (Join-Path $root 'NearKeyProvider.dll')
   New-ItemProperty -LiteralPath "$cls\InprocServer32" -Name ThreadingModel -Value Apartment -PropertyType String | Out-Null
   New-Item -Path $cp | Out-Null
   Set-Item -LiteralPath $cp -Value 'NearKey PC'
   $link=(New-Object -ComObject WScript.Shell).CreateShortcut($shortcut)
   $link.TargetPath=$exe
   $link.WorkingDirectory=$root
   $link.Save()
   Write-Host '安装完成。在开始菜单搜索 NearKey PC 即可打开配置。'
  }catch{
   $err=$_
   Remove-NearKeyComponents
   throw $err
  }
  Start-Process -FilePath $exe -WorkingDirectory $root
 }
}catch{
 Write-Host $_.Exception.Message -ForegroundColor Red
 Write-Host ("脚本位置 " + $_.InvocationInfo.PositionMessage) -ForegroundColor Yellow
 Read-Host '按回车关闭'
 exit 1
}
