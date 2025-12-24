@echo off
REM Arc Raiders Radar - 依赖下载脚本
REM ================================

echo 正在创建目录结构...
if not exist libs mkdir libs
if not exist libs\unicorn mkdir libs\unicorn
if not exist libs\memprocfs mkdir libs\memprocfs

echo.
echo ========================================
echo 请手动下载以下文件:
echo ========================================
echo.
echo 1. Unicorn Engine (CPU 模拟器)
echo    下载地址: https://github.com/unicorn-engine/unicorn/releases/download/2.1.1/unicorn-2.1.1-win64.zip
echo    解压到: libs\unicorn\
echo.
echo 2. MemProcFS (DMA 内存读取库)
echo    下载地址: https://github.com/ufrisk/MemProcFS/releases
echo    选择最新的 win_x64 版本
echo    解压到: libs\memprocfs\
echo.
echo ========================================
echo 下载完成后，运行 setup_project.bat
echo ========================================
pause
