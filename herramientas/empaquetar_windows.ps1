# 打 Windows 的 .zip：lineage.exe、datos\、LICENSE.txt 和 LEEME.txt。
# 用法（在 Visual Studio 开发者命令行里，x64 或 arm64；架构由环境决定）：
#   powershell -ExecutionPolicy Bypass -File herramientas\empaquetar_windows.ps1 [-Version 0.2.0]
# 产物是 dist\Lineage-<版本>-windows-<架构>.zip，最后一行打印它的路径。由
# .github/workflows/release.yml 调用（compilar.yml 每次 push 也用它生成构建产物）。
#
# - 用 release preset（不带实时控制通道）编译到 build\empaquetado-<架构>。
# - C++ 运行时静态链接（/MT）：用 dumpbin 检查 .exe 不依赖 VCRUNTIME 和 MSVCP，
#   这样在没有 Visual C++ 可再发行组件的电脑上也能跑。
# - datos\ 放在 .exe 旁边：SDL_GetBasePath() 返回的就是可执行文件所在目录。
# - 不做代码签名：Windows SmartScreen 首次会拦（"更多信息" > "仍要运行"）。
#   正式签名还没做（PLAN_PORTADO.md 第 4 阶段）。
# - 不含游戏资源：由玩家自己选目录。
param([string]$Version = "0.0.0")
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")

$arq = $env:VSCMD_ARG_TGT_ARCH  # x64 o arm64: lo define la consola de desarrollador (vcvarsall)
if (-not $arq) { throw "请在 Visual Studio 开发者命令行里运行（vcvarsall x64 或 arm64）。" }

$build = "build/empaquetado-$arq"
# Out-Host：cmake 的输出走控制台，不进脚本的返回值（返回值是 .zip 的路径）。
cmake --preset release -B $build "-DLIN_VERSION=$Version" | Out-Host
if ($LASTEXITCODE) { throw "cmake：配置失败" }
cmake --build $build --target lineage | Out-Host
if ($LASTEXITCODE) { throw "cmake：编译失败" }

# 不含 Visual C++ 运行时的 DLL：只保留系统自带的 DLL。
foreach ($exe in "lineage.exe") {
    $deps = dumpbin /nologo /dependents (Join-Path $build $exe) | Out-String
    if ($deps -match "(?i)(vcruntime|msvcp|ucrtbased|vcruntime\d+d)\w*\.dll") {
        throw "$exe 依赖 Visual C++ 运行时（$($Matches[0])）：应当静态链接（/MT）"
    }
}

$nombre = "Lineage-$Version-windows-$arq"
$raiz = Join-Path "dist" $nombre
if (Test-Path $raiz) { Remove-Item -Recurse -Force $raiz }
New-Item -ItemType Directory -Force $raiz | Out-Null
Copy-Item (Join-Path $build "lineage.exe") $raiz
Copy-Item -Recurse datos (Join-Path $raiz "datos")
Copy-Item LICENSE (Join-Path $raiz "LICENSE.txt")
Copy-Item herramientas/windows/LEEME.txt $raiz

$zip = Join-Path "dist" "$nombre.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $raiz -DestinationPath $zip
Remove-Item -Recurse -Force $raiz
Write-Output $zip
