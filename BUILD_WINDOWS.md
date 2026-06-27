# Building goQuant4 on Windows

## Prerequisites

Before building, you need to install:

1. **CMake** (3.10+) - Download from https://cmake.org/download/
2. **C++ Compiler** - Either:
   - **Visual Studio 2017+** (recommended) - Install with "Desktop development with C++" workload
   - **MinGW-w64** - Download from https://www.mingw-w64.org/
3. **OpenSSL** - Choose one method:
   - **Option A (Recommended):** Install via vcpkg (see below)
   - **Option B:** Download pre-built binaries from https://slproweb.com/products/Win32OpenSSL.html
   - **Option C:** Build from source
4. **Boost** - Choose one method:
   - **Option A (Recommended):** Install via vcpkg (see below)
   - **Option B:** Download from https://www.boost.org/users/download/
   - **Option C:** Build from source

## Method 1: Using vcpkg (Recommended)

vcpkg is Microsoft's C++ package manager and makes dependency management easier.

### Step 1: Install vcpkg
```powershell
# Clone vcpkg
git clone https://github.com/Microsoft/vcpkg.git C:\vcpkg
cd C:\vcpkg

# Bootstrap vcpkg
.\bootstrap-vcpkg.bat

# Integrate with Visual Studio (if using VS)
.\vcpkg integrate install
```

### Step 2: Install Dependencies
```powershell
# Install OpenSSL and Boost
.\vcpkg install openssl:x64-windows
.\vcpkg install boost-system:x64-windows
.\vcpkg install boost-thread:x64-windows
```

### Step 3: Configure CMake with vcpkg
```powershell
cd C:\Users\princ\Downloads\goQuant_Sarvagya_Gupta\goQuant4
cd build
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake
```

### Step 4: Build
```powershell
# If using Visual Studio generator
cmake --build . --config Release

# Or open the generated .sln file in Visual Studio
```

## Method 2: Manual Installation

### Step 1: Install OpenSSL

Download and install OpenSSL from: https://slproweb.com/products/Win32OpenSSL.html

After installation, set environment variable:
```powershell
$env:OPENSSL_ROOT_DIR = "C:\Program Files\OpenSSL-Win64"
```

### Step 2: Install Boost

Download Boost from: https://www.boost.org/users/download/

Extract to a location (e.g., `C:\boost`) and set:
```powershell
$env:BOOST_ROOT = "C:\boost"
```

### Step 3: Configure CMake
```powershell
cd build
cmake .. -DOPENSSL_ROOT_DIR="$env:OPENSSL_ROOT_DIR" -DBOOST_ROOT="$env:BOOST_ROOT"
```

### Step 4: Build
```powershell
cmake --build . --config Release
```

## Method 3: Using Visual Studio (Easiest if you have VS installed)

### Step 1: Open Visual Studio Developer Command Prompt
- Search for "Developer Command Prompt for VS" in Start menu

### Step 2: Install dependencies via vcpkg (if not already done)
```cmd
cd C:\vcpkg
vcpkg install openssl:x64-windows boost-system:x64-windows boost-thread:x64-windows
```

### Step 3: Configure and Build
```cmd
cd C:\Users\princ\Downloads\goQuant_Sarvagya_Gupta\goQuant4\build
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

## Quick Build Commands Summary

Once dependencies are installed:

```powershell
# Navigate to build directory
cd build

# Configure (choose appropriate method)
# With vcpkg:
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake

# Or with manual paths:
cmake .. -DOPENSSL_ROOT_DIR="C:\Program Files\OpenSSL-Win64" -DBOOST_ROOT="C:\boost"

# Build
cmake --build . --config Release

# Run the executable
.\Release\synthetic_arb_engine.exe
```

## Troubleshooting

### CMake can't find OpenSSL
- Set `OPENSSL_ROOT_DIR` environment variable or pass it to cmake: `-DOPENSSL_ROOT_DIR="path/to/openssl"`
- Make sure OpenSSL includes both `lib` and `include` directories

### CMake can't find Boost
- Set `BOOST_ROOT` environment variable or pass it to cmake: `-DBOOST_ROOT="path/to/boost"`
- Make sure Boost is built or use pre-built binaries

### Compiler not found
- Make sure Visual Studio is installed with C++ workload
- Or install MinGW-w64 and add it to PATH

### Linker errors
- Ensure all dependencies are built for the same architecture (x64 vs x86)
- Check that library paths are correct

