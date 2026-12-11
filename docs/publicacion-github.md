# Publicación en GitHub — reparto en dos partes

Este documento explica cómo subir el entregable de la fase 3 sin que los dos
integrantes se sobrescriban. El repositorio es:

```text
https://github.com/Jchino24/Implementaci-n-Analizador-Lexico
```

## 1. Reparto

| Parte | Contenido | Responsable |
|---|---|---|
| **A — Código y documentación** | `src/`, `CMakeLists.txt`, `README.md`, `docs/` (incluye el informe DOCX/PDF) | Integrante A |
| **B — Pruebas y evidencias** | `casos_de_prueba/`, `evidencias/`, `pruebas/` | Integrante B (compañero) |
| **Publicación** | `git add`, `commit`, `pull --rebase`, `push` | Ambos |

La parte B se entrega también en `entrega/para-companero/`, con las carpetas
`casos_de_prueba/`, `evidencias/` y `pruebas/` listas para copiar.

## 2. Requisitos

- Tener `git` instalado y acceso de escritura al repositorio.
- Tener un compilador C++17 (`g++`, `clang++` o MSVC) para ejecutar las pruebas.
- Haber recibido la carpeta de la parte que corresponde.

## 3. Parte A — código y documentación

```bash
git clone https://github.com/Jchino24/Implementaci-n-Analizador-Lexico.git
cd Implementaci-n-Analizador-Lexico

# Copiar desde la entrega:
#   src/
#   CMakeLists.txt
#   README.md
#   docs/

git status
git add src CMakeLists.txt README.md docs
git commit -m "Fase 3: analizador semántico y documentación"
git pull --rebase
git push
```

Verificar que se subieron el código, el README y el informe (`docs/`).

## 4. Parte B — pruebas y evidencias (compañero)

```bash
git clone https://github.com/Jchino24/Implementaci-n-Analizador-Lexico.git
cd Implementaci-n-Analizador-Lexico

# Copiar desde entrega/para-companero/:
#   casos_de_prueba/
#   evidencias/
#   pruebas/
```

### 4.1. Ejecutar las pruebas

Linux, macOS o Git Bash:

```bash
./pruebas/ejecutar_pruebas.sh
```

Windows PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
```

Resultado esperado:

```text
Total de casos:  63
Aprobados:       63
Fallidos:        0
Válidos:         21
Inválidos:       42
```

Si el resumen no coincide, revisar que se hayan copiado las tres carpetas
completas y que el compilador esté disponible.

### 4.2. Subir la parte B

```bash
git status
git add casos_de_prueba evidencias pruebas
git commit -m "Fase 3: pruebas y evidencias"
git pull --rebase
git push
```

La parte A debe estar publicada primero. Si no lo está, ejecutar
`git pull --rebase` cuando el otro integrante termine y volver a hacer `push`.

## 5. Verificación después de subir

```bash
git log --oneline -5
git status
```

Debe aparecer un commit por parte y el árbol de trabajo limpio. En GitHub se
deben ver:

- 63 archivos `.lp` en `casos_de_prueba/`.
- 65 archivos `.txt` en `evidencias/` (63 casos + `resumen.txt` +
  `demostracion_fases.txt`).
- Los dos scripts en `pruebas/`.
- `README.md`, `docs/informe-tecnico.docx`, `docs/informe-tecnico.pdf` y
  `docs/tabla-simbolos.md`.

Conteo rápido en PowerShell:

```powershell
(Get-ChildItem casos_de_prueba -Filter *.lp).Count
(Get-ChildItem evidencias -Filter *.txt).Count
```

## 6. Si hay conflictos

```bash
git pull --rebase
# resolver los archivos marcados
git add <archivo-resuelto>
git rebase --continue
git push
```

Para evitar conflictos, no subir los mismos archivos en las dos partes. La
parte A toca `src/`, `CMakeLists.txt`, `README.md` y `docs/`; la parte B toca
`casos_de_prueba/`, `evidencias/` y `pruebas/`.

## 7. Opción con rama y Pull Request

Si prefieren revisar antes de integrar:

```bash
git checkout -b fase-3-pruebas
git add casos_de_prueba evidencias pruebas
git commit -m "Fase 3: pruebas y evidencias"
git push -u origin fase-3-pruebas
```

Luego abrir un Pull Request en GitHub y fusionarlo con la rama principal.

## 8. Lista de verificación

- [ ] El repositorio tiene la fase 3 integrada.
- [ ] `casos_de_prueba/` contiene 63 programas `.lp`.
- [ ] `evidencias/` contiene 65 archivos `.txt`.
- [ ] `pruebas/ejecutar_pruebas.sh` y `pruebas/ejecutar_pruebas.ps1` están
      subidos.
- [ ] `README.md` tiene las instrucciones de compilación y ejecución.
- [ ] `docs/informe-tecnico.pdf` y `docs/informe-tecnico.docx` están subidos.
- [ ] La suite se ejecutó y dio `63/63`.
- [ ] No se subió `build/` ni archivos `.exe`.
- [ ] Cada integrante hizo al menos un commit verificable.
