param(
    [ValidateSet('Debug', 'Release')][string]$Configuration = 'Release',
    [string]$CubeIDE = 'C:\ST\STM32CubeIDE_1.18.1\STM32CubeIDE'
)
$ErrorActionPreference = 'Stop'
$builder = Join-Path $CubeIDE 'headless-build.bat'
$tools = Get-ChildItem "$CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*\tools\bin\arm-none-eabi-objcopy.exe" |
    Sort-Object FullName -Descending | Select-Object -First 1
if (!(Test-Path $builder) -or !$tools) { throw "CubeIDE or GNU tools missing in $CubeIDE" }

# Build a snapshot to avoid modifying the user's Eclipse workspace and Debug outputs.
$temp = Join-Path ([IO.Path]::GetTempPath()) ('nor-build-' + [guid]::NewGuid().ToString('N'))
$project = Join-Path $temp 'programm'
$dest = Join-Path $PSScriptRoot "artifacts\$Configuration"
New-Item -ItemType Directory -Path $project | Out-Null
New-Item -ItemType Directory -Path $dest -Force | Out-Null
foreach ($item in 'Core','Drivers','Middlewares','USB_DEVICE','.settings','.project','.cproject','programm.ioc','STM32H723ZGTX_FLASH.ld','STM32H723ZGTX_RAM.ld') {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $item) -Destination $project -Recurse
}
$log = Join-Path $temp 'build.log'
& $builder -data "$temp\workspace" -import $project -cleanBuild "programm/$Configuration" *> $log
$rc = $LASTEXITCODE
Get-Content $log -Tail 10
$dir = Join-Path $project $Configuration
$elf = Join-Path $dir 'programm.elf'
if ($rc -ne 0 -or !(Test-Path $elf) -or (Select-String -Path $log -Pattern ': (fatal )?error:')) {
    throw "Build failed. See $log"
}
foreach ($format in 'binary','ihex') {
    $ext = if ($format -eq 'binary') { 'bin' } else { 'hex' }
    & $tools.FullName -O $format $elf "$dir\programm.$ext"
    if ($LASTEXITCODE) { throw "objcopy failed for $ext" }
}
Get-ChildItem $dir -Filter *.su -Recurse | Sort-Object FullName | Get-Content | Set-Content "$dir\stack.tsv" -Encoding ascii
Copy-Item -Path "$dir\programm.elf","$dir\programm.map","$dir\programm.bin","$dir\programm.hex","$dir\stack.tsv",$log -Destination $dest
Get-FileHash "$dest\programm.bin" | Format-List
Write-Output "Artifacts: $dest"
Write-Output "Build tree: $temp"
