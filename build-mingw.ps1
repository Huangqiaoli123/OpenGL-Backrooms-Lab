$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build-mingw'
$obj = Join-Path $out 'obj'
New-Item -ItemType Directory -Force -Path $obj | Out-Null
Push-Location $root

$common = @('-D_GLFW_WIN32', '-I', 'glfw-3.4/include', '-I', 'glfw-3.4/src')
$glfwSources = @(
    'context.c','init.c','input.c','monitor.c','platform.c','vulkan.c','window.c',
    'egl_context.c','osmesa_context.c','null_init.c','null_joystick.c','null_monitor.c','null_window.c',
    'win32_init.c','win32_joystick.c','win32_module.c','win32_monitor.c','win32_thread.c',
    'win32_time.c','win32_window.c','wgl_context.c'
)
$objects = @()
foreach ($source in $glfwSources) {
    $input = "glfw-3.4/src/$source"
    $output = Join-Path $obj "$source.o"
    & gcc @common -c $input -o $output
    if ($LASTEXITCODE -ne 0) { throw "Failed to compile GLFW: $source" }
    $objects += $output
}

$gladObj = Join-Path $obj 'glad.o'
& gcc -I 'glad/include' -c 'glad/src/glad.c' -o $gladObj
if ($LASTEXITCODE -ne 0) { throw 'Failed to compile GLAD' }

$mainObj = Join-Path $obj 'main.o'
& g++ -std=c++17 -O2 -Wall -Wextra -I 'glad/include' -I 'glfw-3.4/include' -I 'glm' -I '.' -c 'main.cpp' -o $mainObj
if ($LASTEXITCODE -ne 0) { throw 'Failed to compile main.cpp' }

$exe = Join-Path $out 'BackroomsLab.exe'
& g++ $mainObj $gladObj @objects -o $exe -lopengl32 -lgdi32 -luser32 -lshell32
if ($LASTEXITCODE -ne 0) { throw 'Failed to link executable' }
Copy-Item -LiteralPath (Join-Path $root 'shaders') -Destination $out -Recurse -Force
Pop-Location
Write-Host "Build succeeded: $exe" -ForegroundColor Green
Write-Host "Run: .\build-mingw\BackroomsLab.exe"
