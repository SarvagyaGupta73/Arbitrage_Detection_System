# Install Dependencies for goQuant4
Write-Host "=== Installing OpenSSL and Boost ===" -ForegroundColor Green
Write-Host ""

$depsDir = "C:\MinGW\dependencies"
$opensslDir = "$depsDir\openssl"
$boostDir = "$depsDir\boost"

# Create directories
New-Item -ItemType Directory -Path $depsDir -Force | Out-Null
New-Item -ItemType Directory -Path $opensslDir -Force | Out-Null
New-Item -ItemType Directory -Path $boostDir -Force | Out-Null

# Check if OpenSSL is already installed
if (Test-Path "$opensslDir\lib\libssl.a" -or Test-Path "$opensslDir\lib\libssl.dll.a") {
    Write-Host "OpenSSL already found at $opensslDir" -ForegroundColor Green
} else {
    Write-Host "OpenSSL not found. Please download and install:" -ForegroundColor Yellow
    Write-Host "1. Visit: https://slproweb.com/products/Win32OpenSSL.html" -ForegroundColor Cyan
    Write-Host "2. Download: Win64 OpenSSL v3.3.x Light" -ForegroundColor Cyan
    Write-Host "3. Install to: $opensslDir" -ForegroundColor Cyan
    Write-Host ""
    Write-Host "After installation, press Enter to continue..."
    Read-Host
}

# Download Boost
if (Test-Path "$boostDir\lib\libboost_system.a" -or Test-Path "$boostDir\stage\lib\libboost_system.a") {
    Write-Host "Boost already found at $boostDir" -ForegroundColor Green
} else {
    Write-Host "Downloading Boost..." -ForegroundColor Yellow
    $boostVersion = "1.85.0"
    $boostZip = "$depsDir\boost.zip"
    
    try {
        Write-Host "Downloading Boost $boostVersion (this may take a few minutes)..." -ForegroundColor Cyan
        $boostUrl = "https://archives.boost.io/release/$boostVersion/source/boost_$($boostVersion.Replace('.', '_')).zip"
        Invoke-WebRequest -Uri $boostUrl -OutFile $boostZip -UseBasicParsing
        
        Write-Host "Extracting Boost..." -ForegroundColor Cyan
        Expand-Archive -Path $boostZip -DestinationPath $depsDir -Force
        
        # Find and rename extracted folder
        $extracted = Get-ChildItem $depsDir -Directory | Where-Object { $_.Name -like "boost_*" } | Select-Object -First 1
        if ($extracted) {
            if (Test-Path $boostDir) {
                Remove-Item $boostDir -Recurse -Force
            }
            Move-Item $extracted.FullName $boostDir
        }
        
        Remove-Item $boostZip -Force
        Write-Host "Boost extracted successfully!" -ForegroundColor Green
        
        Write-Host ""
        Write-Host "Building Boost libraries (this will take 10-20 minutes)..." -ForegroundColor Yellow
        Write-Host "Please be patient..." -ForegroundColor Yellow
        
        Push-Location $boostDir
        .\bootstrap.bat gcc
        if ($LASTEXITCODE -eq 0) {
            .\b2 toolset=gcc --with-system --with-thread variant=release link=static threading=multi -j4
        }
        Pop-Location
        
        if ($LASTEXITCODE -eq 0) {
            Write-Host "Boost built successfully!" -ForegroundColor Green
        } else {
            Write-Host "Boost build had issues. You may need to build manually." -ForegroundColor Yellow
        }
    } catch {
        Write-Host "Failed to download Boost automatically: $_" -ForegroundColor Red
        Write-Host ""
        Write-Host "Please download manually:" -ForegroundColor Yellow
        Write-Host "1. Visit: https://www.boost.org/users/download/" -ForegroundColor Cyan
        Write-Host "2. Download boost_$($boostVersion.Replace('.', '_')).zip" -ForegroundColor Cyan
        Write-Host "3. Extract to: $boostDir" -ForegroundColor Cyan
        Write-Host "4. Build: cd $boostDir && .\bootstrap.bat gcc && .\b2 toolset=gcc --with-system --with-thread" -ForegroundColor Cyan
    }
}

Write-Host ""
Write-Host "=== Installation Complete ===" -ForegroundColor Green
Write-Host "OpenSSL: $opensslDir" -ForegroundColor Cyan
Write-Host "Boost: $boostDir" -ForegroundColor Cyan




