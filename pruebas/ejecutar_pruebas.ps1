# ---------------------------------------------------------------------------
# Compila el proyecto (si hace falta) y ejecuta todos los casos .lp.
# Los archivos cuyo nombre empieza por "valido_" deben terminar con codigo 0.
# Los archivos cuyo nombre empieza por "invalido_" deben terminar con codigo 1.
#
# Uso:
#   powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
#   powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1 -Recompilar
# ---------------------------------------------------------------------------
[CmdletBinding()]
param(
    [switch]$Recompilar
)

$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$build = Join-Path $root 'build'
$bin = Join-Path $build 'analizador.exe'
$evidencias = Join-Path $root 'evidencias'
$resumen = Join-Path $evidencias 'resumen.txt'

New-Item -ItemType Directory -Force -Path $build, $evidencias | Out-Null

if ($Recompilar -or -not (Test-Path $bin)) {
    Write-Host '== Compilando el proyecto =='
    $gxx = Get-Command g++ -ErrorAction SilentlyContinue
    $cmake = Get-Command cmake -ErrorAction SilentlyContinue

    if ($gxx) {
        $fuentes = Get-ChildItem (Join-Path $root 'src') -Filter '*.cpp' |
            ForEach-Object { $_.FullName }
        & $gxx.Source -std=c++17 -Wall -Wextra -O2 -static -static-libgcc `
            -static-libstdc++ -o $bin $fuentes
        if ($LASTEXITCODE -ne 0) {
            Write-Error 'La compilación con g++ falló.'
            exit 2
        }
    } elseif ($cmake) {
        & $cmake.Source -S $root -B $build -DCMAKE_BUILD_TYPE=Release
        & $cmake.Source --build $build -j
        if ($LASTEXITCODE -ne 0) {
            Write-Error 'La compilación con cmake falló.'
            exit 2
        }
        $otro = Join-Path $build 'analizador'
        if (-not (Test-Path $bin) -and (Test-Path $otro)) {
            $bin = $otro
        }
    } else {
        Write-Error 'No se encontró g++ ni cmake para compilar.'
        exit 2
    }
    Write-Host ''
}

$utf8 = New-Object System.Text.UTF8Encoding($false)
$lineasResumen = New-Object System.Collections.Generic.List[string]
$lineasResumen.Add('RESUMEN DE PRUEBAS - ANALIZADOR LP (ENTREGABLE 3)')
$lineasResumen.Add('Generado por: pruebas/ejecutar_pruebas.ps1')
$lineasResumen.Add('Fecha: ' + (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
$lineasResumen.Add('======================================================================')

$archivos = Get-ChildItem (Join-Path $root 'casos_de_prueba') -Filter '*.lp' |
    Sort-Object Name

if ($archivos.Count -eq 0) {
    Write-Error 'No hay archivos .lp en casos_de_prueba/.'
    exit 2
}

Write-Host '== Ejecutando casos de prueba =='
Write-Host ('{0,-8} {1,-46} {2,-10} {3,-10}' -f 'ESTADO', 'ARCHIVO', 'ESPERADO', 'OBTENIDO')
Write-Host ('{0,-8} {1,-46} {2,-10} {3,-10}' -f '------', '-------', '--------', '--------')

$total = 0
$aprobadas = 0
$fallidas = 0
$validos = 0
$invalidos = 0
$invalidosSemanticos = 0

foreach ($archivo in $archivos) {
    $nombre = [System.IO.Path]::GetFileNameWithoutExtension($archivo.Name)
    $esperado = 0
    if ($nombre.StartsWith('invalido_')) {
        $esperado = 1
        $invalidos++
        if ($nombre.StartsWith('invalido_semantico_')) {
            $invalidosSemanticos++
        }
    } else {
        $validos++
    }

    $salida = Join-Path $evidencias ($nombre + '.txt')

    $texto = (& $bin ('casos_de_prueba/' + $archivo.Name) 2>&1 | Out-String)
    $obtenido = $LASTEXITCODE

    [System.IO.File]::WriteAllText($salida, $texto, $utf8)

    $veredictoOk = $false
    if ($esperado -eq 0) {
        $veredictoOk = $texto.Contains('RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE VÁLIDO')
    } else {
        $veredictoOk = $texto.Contains('RESULTADO FINAL: PROGRAMA CON ERRORES') -or
                       $texto.Contains('RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE INVÁLIDO')
    }

    $total++
    if ($obtenido -eq $esperado -and $veredictoOk) {
        $estado = 'OK'
        $aprobadas++
    } else {
        $estado = 'FALLO'
        $fallidas++
    }

    Write-Host ('{0,-8} {1,-46} {2,-10} {3,-10}' -f $estado, $archivo.Name, $esperado, $obtenido)
    $lineasResumen.Add(('{0,-8} {1,-46} esperado={2} obtenido={3} salida=evidencias/{4}.txt' -f `
        $estado, $archivo.Name, $esperado, $obtenido, $nombre))

    if ($obtenido -ne $esperado) {
        Write-Host '  Últimas líneas de la salida:'
        ($texto -split "`n" | Select-Object -Last 8) | ForEach-Object {
            Write-Host ('    ' + $_)
        }
    }
}

$lineasResumen.Add('======================================================================')
$lineasResumen.Add("Total de casos:  $total")
$lineasResumen.Add("Aprobados:       $aprobadas")
$lineasResumen.Add("Fallidos:        $fallidas")
$lineasResumen.Add("Válidos:         $validos")
$lineasResumen.Add("Inválidos:       $invalidos")
$lineasResumen.Add("  - semánticos:  $invalidosSemanticos")
$lineasResumen.Add("  - léxicos/sintácticos: $($invalidos - $invalidosSemanticos)")
$lineasResumen.Add('Evidencias:      evidencias/')
$lineasResumen.Add('======================================================================')

[System.IO.File]::WriteAllLines($resumen, $lineasResumen, $utf8)

Write-Host '======================================================================'
Write-Host "Total de casos:  $total"
Write-Host "Aprobados:       $aprobadas"
Write-Host "Fallidos:        $fallidas"
Write-Host "Válidos:         $validos"
Write-Host "Inválidos:       $invalidos"
Write-Host "  - semánticos:  $invalidosSemanticos"
Write-Host "  - léxicos/sintácticos: $($invalidos - $invalidosSemanticos)"
Write-Host 'Evidencias:      evidencias/'
Write-Host '======================================================================'

if ($fallidas -gt 0) {
    exit 1
}
exit 0
