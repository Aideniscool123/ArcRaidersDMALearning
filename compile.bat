@echo off
echo Checking dependencies...

if not exist "libs\MemProcFS\vmmdll.h" (
    echo [ERROR] MemProcFS not found in libs\MemProcFS. Please run setup_dependencies.py or download manually.
    pause
    exit /b 1
)

if not exist "libs\unicorn\include\unicorn\unicorn.h" (
    echo [ERROR] Unicorn headers not found in libs\unicorn\include. Please download Unicorn 2.1.1 or 2.0.1 and extract to libs\unicorn.
    echo Ensure the structure is libs\unicorn\include\unicorn\unicorn.h and libs\unicorn\unicorn.dll
    pause
    exit /b 1
)

echo Compiling...
g++ -std=c++17 -I src -I libs/MemProcFS -I libs/unicorn/include ^
    src/main.cpp src/emu.cpp src/radar.cpp src/dma_handler.cpp ^
    -L libs/MemProcFS -L libs/unicorn ^
    -l:vmm.dll -l:unicorn.dll ^
    -o ArcRaidersRadar.exe

if %errorlevel% neq 0 (
    echo [ERROR] Compilation failed.
    pause
    exit /b 1
)

echo [SUCCESS] Compilation successful.
echo Copying DLLs...
copy libs\MemProcFS\vmm.dll .
copy libs\MemProcFS\leechcore.dll .
copy libs\MemProcFS\ftd3xx.dll .
copy libs\unicorn\unicorn.dll .

echo Done.
pause
