@echo off
REM Arc Raiders Radar - 项目配置脚本
REM ================================

echo 正在配置项目...

REM 检查 Unicorn
if exist libs\unicorn\unicorn.dll (
    echo [OK] 找到 Unicorn Engine
    copy libs\unicorn\unicorn.dll . >nul 2>&1
    copy libs\unicorn\include\unicorn\*.h src\ >nul 2>&1
) else (
    echo [ERROR] 未找到 libs\unicorn\unicorn.dll
    echo         请先运行 download_deps.bat 下载依赖
)

REM 检查 MemProcFS
if exist libs\memprocfs\vmm.dll (
    echo [OK] 找到 MemProcFS
    copy libs\memprocfs\vmm.dll . >nul 2>&1
    copy libs\memprocfs\leechcore.dll . >nul 2>&1
    copy libs\memprocfs\FTD3XX.dll . >nul 2>&1
) else (
    echo [ERROR] 未找到 libs\memprocfs\vmm.dll
    echo         请先运行 download_deps.bat 下载依赖
)

echo.
echo 配置完成!
pause
