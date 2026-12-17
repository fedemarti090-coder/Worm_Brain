# --- Configurazione ---
$OutExe = "wormbrain.exe"
$ObjDir = "build/obj"

$GlfwInclude = ""
$GlfwLibDir  = ""
$GlfwLink    = "-lglfw3"

$UcrtRoot = "C:/msys64/ucrt64"
if (Test-Path "$UcrtRoot/bin") {
    $env:PATH = "$UcrtRoot/bin;$env:PATH"
}
if ([string]::IsNullOrWhiteSpace($GlfwInclude) -and (Test-Path "$UcrtRoot/include/GLFW/glfw3.h")) {
    $GlfwInclude = "$UcrtRoot/include"
}
if ([string]::IsNullOrWhiteSpace($GlfwLibDir) -and (Test-Path "$UcrtRoot/lib")) {
    $GlfwLibDir = "$UcrtRoot/lib"
}

$ImGuiDir  = "third_party/imgui"
$ImPlotDir = "third_party/implot"

if (-not (Test-Path "$ImGuiDir/imgui.cpp")) {
    Write-Host "Manca $ImGuiDir/imgui.cpp" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path "$ImPlotDir/implot.cpp")) {
    Write-Host "Manca $ImPlotDir/implot.cpp" -ForegroundColor Red
    exit 1
}

New-Item -ItemType Directory -Force -Path $ObjDir | Out-Null

$Sources = @(
    "main.cpp",
    "$ImGuiDir/imgui.cpp",
    "$ImGuiDir/imgui_draw.cpp",
    "$ImGuiDir/imgui_tables.cpp",
    "$ImGuiDir/imgui_widgets.cpp",
    "$ImGuiDir/backends/imgui_impl_glfw.cpp",
    "$ImGuiDir/backends/imgui_impl_opengl3.cpp",
    "$ImPlotDir/implot.cpp",
    "$ImPlotDir/implot_items.cpp"
)

if (Test-Path "src") {
    Get-ChildItem -Path "src" -Filter "*.cpp" -File | ForEach-Object {
        $rel = $_.FullName.Replace((Get-Location).Path + "\", "").Replace("\", "/")
        if ($Sources -notcontains $rel) {
            $Sources += $rel
        }
    }
}

$Includes = @(
    "-I.",
    "-Isrc",
    "-I$ImGuiDir",
    "-I$ImGuiDir/backends",
    "-I$ImPlotDir"
)

if (-not [string]::IsNullOrWhiteSpace($GlfwInclude)) {
    $Includes += "-I$GlfwInclude"
}

$LibDirs = @()
if (-not [string]::IsNullOrWhiteSpace($GlfwLibDir)) {
    $LibDirs += "-L$GlfwLibDir"
}

$Libs = @(
    $GlfwLink,
    "-lopengl32",
    "-lgdi32"
)

$CommonFlags = @("-std=c++20", "-O2", "-DWORM_USE_IMPLOT") + $Includes
$ObjFiles = @()
$CompiledCount = 0

foreach ($src in $Sources) {
    $safeName = ($src -replace '[\\/:.]', '_') + ".o"
    $objPath = Join-Path $ObjDir $safeName
    $ObjFiles += $objPath

    $needsCompile = $true
    if (Test-Path $objPath) {
        $srcTime = (Get-Item $src).LastWriteTime
        $objTime = (Get-Item $objPath).LastWriteTime
        if ($objTime -gt $srcTime) {
            $needsCompile = $false
        }
    }

    if ($needsCompile) {
        Write-Host "Compilo $src..."
        & g++ @CommonFlags -c $src -o $objPath
        if ($LASTEXITCODE -ne 0) {
            Write-Host "Errore compilando $src (exit code $LASTEXITCODE)" -ForegroundColor Red
            exit $LASTEXITCODE
        }
        $CompiledCount++
    }
}

if ($CompiledCount -eq 0) {
    Write-Host "Nessun file modificato, ricontrollo linking..."
}

Write-Host "Linking di $OutExe..."
& g++ @ObjFiles @LibDirs @Libs -o $OutExe
if ($LASTEXITCODE -ne 0) {
    Write-Host "Errore durante il linking (exit code $LASTEXITCODE)" -ForegroundColor Red
    exit $LASTEXITCODE
}

if (-not (Test-Path $OutExe)) {
    Write-Host "$OutExe non trovato dopo il linking." -ForegroundColor Red
    exit 1
}

Write-Host "Avvio di $OutExe..."
& ".\$OutExe"
Write-Host "Processo terminato con codice: $LASTEXITCODE"