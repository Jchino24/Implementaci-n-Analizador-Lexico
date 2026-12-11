# Analizador Léxico, Sintáctico y Semántico del Lenguaje LP

**Entregable 3 – Fase semántica integrada al compilador**

Integrantes:

- Jose David Choquehuanca Calcina
- Jose Carlos Chino Nina

Compilador académico para el lenguaje **LP**. Integra el analizador léxico y el
analizador sintáctico de las fases anteriores, construye el AST y ejecuta el
**análisis semántico** con una tabla de símbolos que registra tipos, anchos,
desplazamientos, contextos y ámbitos.

El compilador **no ejecuta** el programa ni genera código máquina: valida el
programa y reporta errores léxicos, sintácticos y semánticos.

---

## 1. Funcionalidades

### Fase léxica

- Identificadores, enteros, decimales, textos y palabras reservadas.
- Comentarios de una línea (`// ...`).
- Operadores aritméticos, relacionales, lógicos y símbolos especiales.
- Errores léxicos con línea y columna.

### Fase sintáctica

- Parser por descenso recursivo con un token de lookahead.
- Gramática completa de LP: funciones, `main`, bloques, declaraciones,
  `scanf`, `println`, asignación, `if/else`, `while`, llamadas y `return`.
- AST con nodos de programa, funciones, bloques, declaraciones, comandos y
  expresiones.
- Recuperación de errores para reportar más de uno cuando es viable.
- Cada nodo del AST conserva la línea y columna del token que lo originó.

### Fase semántica

- Tabla de símbolos con **nombre, tipo, ancho, offset, contexto, categoría,
  ámbito, nivel, línea, columna y firma**.
- Registro de funciones en dos pasadas: una función puede llamar a otra
  declarada más adelante.
- Cálculo de tipos, anchos y offsets según el esquema de referencia:
  `char = 1`, `boolean = 1`, `int = 4`, `float = 8`.
- Arreglos multidimensionales con ancho total
  `dimensión1 × dimensión2 × ... × ancho_base`.
- Ámbitos: global, función y bloques anidados, con detección de duplicados en
  el mismo ámbito y *shadowing* en ámbitos internos.
- Validación de expresiones, asignaciones, condiciones, índices, llamadas y
  valores de retorno.
- Diagnóstico con código (`SEM01`…`SEM15`), línea, columna, fragmento de código
  y sugerencia.
- Resultado global: programa semánticamente válido o inválido.

---

## 2. Arquitectura

```text
 archivo .lp
      |
      v
 +-----------+     vector<Token>     +-----------+     AST      +-------------+
 |   Lexer   | --------------------> |  Parser   | -----------> |  Semántico  |
 +-----------+                       +-----------+              +-------------+
      |                                   |                            |
      v                                   v                            v
 errores léxicos                    errores sintácticos        tabla de símbolos
                                                                 errores semánticos
```

| Módulo | Responsabilidad |
|---|---|
| `src/Token.h/.cpp` | Tipos de token y nombres legibles. |
| `src/Lexer.h/.cpp` | Convierte caracteres en tokens. |
| `src/Ast.h` | Nodo genérico del AST con `tipo`, `valor`, `linea`, `columna` e `hijos`. |
| `src/Parser.h/.cpp` | Descenso recursivo, construcción del AST y errores sintácticos. |
| `src/Semantico.h/.cpp` | Tipos, tabla de símbolos, ámbitos y reglas semánticas. |
| `src/main.cpp` | CLI y reporte de tokens, AST, tabla, diagnósticos y resultado. |

---

## 3. Tabla de símbolos

La tabla se construye durante el análisis semántico. Cada entrada contiene:

| Campo | Descripción |
|---|---|
| `nombre` | Lexema del identificador. |
| `tipo` | Tipo base o compuesto: `int`, `float[10]`, `int[3][3]`, etc. |
| `ancho` | Tamaño en unidades del esquema (`int = 4`, `float = 8`, etc.). |
| `offset` | Desplazamiento dentro del contexto (función). |
| `contexto` | Función a la que pertenece (`main`, `suma`, ...) o `global` para funciones. |
| `categoria` | `funcion`, `parametro` o `variable`. |
| `ambito` | Etiqueta del ámbito: `global`, `main`, `main.bloque1`, ... |
| `nivel` | `0` global, `1` función, `2` o más bloque anidado. |
| `linea` / `columna` | Ubicación de la declaración. |
| `firma` | Solo funciones: `suma(int a, int b) -> int`. |

Ejemplo de salida para `valido_semantico_funciones.lp`:

```text
TABLA DE SÍMBOLOS
#   NOMBRE      TIPO       ANCHO  OFFSET  CONTEXTO  CATEGORIA  AMBITO   NIVEL LINEA
1   sumar       int        0      0       global    funcion    global   0     1
2   mitad       float      0      0       global    funcion    global   0     7
3   mostrar     void       0      0       global    funcion    global   0     11
4   main        void       0      0       global    funcion    global   0     15
5   a           int        4      0       sumar     parametro  sumar    1     1
6   b           int        4      4       sumar     parametro  sumar    1     1
7   resultado   int        4      8       sumar     variable   sumar    1     2
8   valor       float      8      0       mitad     parametro  mitad    1     7
9   valor       int        4      0       mostrar   parametro  mostrar  1     11
10  x           int        4      0       main      variable   main     1     16
11  y           float      8      4       main      variable   main     1     17
```

Reglas de actualización:

1. Cada función se registra en el ámbito global con ancho `0` y offset `0`.
2. Al entrar a una función se crea su ámbito, se reinicia el offset a `0` y se
   insertan los parámetros en orden.
3. Cada parámetro o variable ocupa `offset` actual y luego el offset se
   incrementa en su ancho.
4. Las variables locales continúan el offset después de los parámetros.
5. Los bloques anidados crean un ámbito nuevo; sus variables reciben offsets
   consecutivos dentro del mismo contexto y desaparecen al salir del bloque.
6. Una redeclaración en el mismo ámbito se rechaza y no se inserta.

---

## 4. Reglas semánticas implementadas

| Código | Regla | Comprobación |
|---|---|---|
| S1 / `SEM01` | Variable declarada antes de usarse | Búsqueda en ámbitos visibles. |
| S2 / `SEM03` | Sin duplicados en el mismo ámbito | Funciones, parámetros y variables. |
| S3 / `SEM04` | Asignación compatible | Se permite `int → float`; se rechaza `float → int`, texto → numérico, etc. |
| S4 / `SEM05` | Aritmética con operandos numéricos | `+ - * / %` exigen `int` o `float`. |
| S5 / `SEM06` | Lógica con operandos booleanos | `&&`, `\|\|`, `!`. |
| S6 / `SEM07` | Comparaciones entre tipos compatibles | Producen `boolean`. |
| S7 / `SEM08` | Condiciones de `if` y `while` booleanas | Se rechaza una condición numérica. |
| S8 / `SEM09` | Índices de arreglos enteros | Solo `int`. |
| S9 / `SEM11` | Llamadas correctas | Función declarada, cantidad y tipos de argumentos. |
| S10 / `SEM12` | `return` compatible | Tipo del valor vs. tipo de retorno. |

Reglas adicionales:

- `SEM02`: una función no se usa como variable y una variable no se llama como
  función.
- `SEM10`: uso incorrecto de arreglos (índices de más, indexar un escalar,
  asignar o imprimir un arreglo completo).
- `SEM13`: tipo o dimensión inválida (por ejemplo, `int[0]`).
- `SEM14`: una función `void` usada como valor.
- `SEM15`: destinos inválidos de `scanf` y términos inválidos de `println`.

### Conversiones y decisiones documentadas

- **`int → float`** es la única conversión implícita permitida.
- **`float → int`** se rechaza porque requiere una conversión explícita, que el
  lenguaje no ofrece.
- Un **literal de texto de un solo carácter** (`"A"`) se considera `char`.
  Un texto de dos o más caracteres es `texto` y no se asigna a `int`.
- **`main`** se registra como función `void`, pero su `return` con valor
  numérico se acepta como código de salida. Así se conserva el ejemplo del
  curso `void main() { ... return edad; }`. Las demás funciones `void`
  rechazan cualquier `return` con valor.
- `%` acepta operandos numéricos según la regla S4 del material.

### Tamaños de tipos

| Tipo base | `type` | `width` |
|---|---|---|
| `char` | `char` | 1 |
| `float` | `float` | 8 |
| `int` | `int` | 4 |
| `boolean` | `boolean` | 1 |

El ancho de un arreglo es el producto de sus dimensiones por el ancho base:
`int[10]` → 40, `int[2][3]` → 24, `float[2][3]` → 48.

---

## 5. Gramática

```bnf
PROGRAMA                -> LISTA_FUNCIONES PRINCIPAL
LISTA_FUNCIONES         -> DECLARACION_FUNCION LISTA_FUNCIONES | ε
DECLARACION_FUNCION     -> TIPO_RETORNO id ( PARAMETROS ) BLOQUE
TIPO_RETORNO            -> TIPO | void
TIPO                    -> TIPO_BASE DIMENSION
TIPO_BASE               -> char | float | int | boolean
DIMENSION               -> [ num_int ] DIMENSION | ε
PARAMETROS              -> TIPO id LISTA_PARAMETROS | ε
LISTA_PARAMETROS        -> , TIPO id LISTA_PARAMETROS | ε
PRINCIPAL               -> [void] main ( ) BLOQUE
BLOQUE                  -> { LISTA_VARIABLES COMANDOS }
LISTA_VARIABLES         -> TIPO id LISTA_ID ; LISTA_VARIABLES | ε
LISTA_ID                -> , id LISTA_ID | ε
COMANDOS                -> COMANDO COMANDOS | ε
COMANDO                 -> LECTURA | ESCRITURA | ASIGNACION | FUNCION
                         | SELECCION | MIENTRAS | RETORNO
LECTURA                 -> scanf ( TERMINO_LECTURA NUEVO_TERMINO_LECTURA ) ;
TERMINO_LECTURA         -> id DIMENSION2
NUEVO_TERMINO_LECTURA   -> , TERMINO_LECTURA NUEVO_TERMINO_LECTURA | ε
DIMENSION2              -> [ EXPRESION_ADITIVA ] DIMENSION2 | ε
ESCRITURA               -> println ( TERMINO_ESCRITURA NUEVO_TERMINO_ESCRITURA ) ;
TERMINO_ESCRITURA       -> id DIMENSION2 | CONSTANTE | texto
NUEVO_TERMINO_ESCRITURA -> , TERMINO_ESCRITURA NUEVO_TERMINO_ESCRITURA | ε
SELECCION               -> if ( EXPRESION ) BLOQUE SINO
SINO                    -> else BLOQUE | ε
MIENTRAS                -> while ( EXPRESION ) BLOQUE
ASIGNACION              -> id = COMPLEMENTO ;
COMPLEMENTO             -> EXPRESION | FUNCION
FUNCION                 -> func id ( ARGUMENTOS )
ARGUMENTOS              -> EXPRESION NUEVO_ARGUMENTO | ε
NUEVO_ARGUMENTO         -> , EXPRESION NUEVO_ARGUMENTO | ε
RETORNO                 -> return EXPRESION ;
EXPRESION               -> EXPRESION_O
EXPRESION_O             -> EXPRESION_Y EXPRESION_O2
EXPRESION_O2            -> || EXPRESION_Y EXPRESION_O2 | ε
EXPRESION_Y             -> EXPRESION_RELACIONAL EXPRESION_Y2
EXPRESION_Y2            -> && EXPRESION_RELACIONAL EXPRESION_Y2 | ε
EXPRESION_RELACIONAL    -> EXPRESION_ADITIVA EXPRESION_RELACIONAL2
EXPRESION_RELACIONAL2   -> comp EXPRESION_ADITIVA | ε
EXPRESION_ADITIVA       -> EXPRESION_MULTIPLICATIVA EXPRESION_ADITIVA2
EXPRESION_ADITIVA2      -> OPERADOR_ADITIVO EXPRESION_MULTIPLICATIVA
                           EXPRESION_ADITIVA2 | ε
OPERADOR_ADITIVO        -> + | -
EXPRESION_MULTIPLICATIVA-> FACTOR EXPRESION_MULTIPLICATIVA2
EXPRESION_MULTIPLICATIVA2 -> OPERADOR_MULTIPLICATIVO FACTOR
                           EXPRESION_MULTIPLICATIVA2 | ε
OPERADOR_MULTIPLICATIVO -> * | / | %
FACTOR                  -> SIGNO TERMINO | texto | ! FACTOR | ( EXPRESION )
TERMINO                 -> id DIMENSION2 | CONSTANTE
SIGNO                   -> + | - | ε
CONSTANTE               -> num_int | num_dec
```

`void main()` se acepta por compatibilidad con el ejemplo del curso.

---

## 6. Estructura del repositorio

```text
├── CMakeLists.txt
├── README.md
├── src/
│   ├── Ast.h                 # Nodo del AST con posición
│   ├── Token.h / Token.cpp   # Tokens
│   ├── Lexer.h / Lexer.cpp   # Analizador léxico
│   ├── Parser.h / Parser.cpp # Parser + AST
│   ├── Semantico.h / .cpp    # Tipos, tabla de símbolos y reglas semánticas
│   ├── Consola.h / .cpp      # Configuración UTF-8 de la consola (Windows)
│   └── main.cpp              # CLI y reportes de las tres fases
├── casos_de_prueba/          # 21 válidos y 42 inválidos
├── pruebas/
│   ├── ejecutar_pruebas.sh   # Linux/macOS/Git Bash
│   └── ejecutar_pruebas.ps1  # Windows PowerShell
├── evidencias/               # Salida completa de cada caso
└── docs/
    ├── informe-tecnico.md
    ├── informe-tecnico.docx  # Informe para entrega
    ├── informe-tecnico.pdf   # Versión PDF (7 páginas)
    ├── tabla-simbolos.md
    ├── publicacion-github.md  # Reparto y comandos para subir en dos partes
    └── guia-sustentacion.md
```

---

## 7. Compilación y ejecución

### Requisitos

- Compilador C++17 (`g++`, `clang++` o MSVC).
- Opcional: CMake 3.16 o superior.
- Windows: PowerShell para el script de pruebas (o Git Bash para el `.sh`).

### Con CMake

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/analizador casos_de_prueba/valido_semantico_funciones.lp
```

En Windows:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
.\build\analizador.exe casos_de_prueba\valido_semantico_funciones.lp
```

Si usa MinGW y CMake elige otro generador, agregue
`-G "MinGW Makefiles"` al primer comando.

### Sin CMake

Linux/macOS:

```bash
g++ -std=c++17 -Wall -Wextra -O2 -o build/analizador src/*.cpp
```

Windows (MinGW):

```powershell
g++ -std=c++17 -Wall -Wextra -O2 -static -o build\analizador.exe src\*.cpp
```

Códigos de salida:

| Código | Significado |
|---|---|
| `0` | Programa semánticamente válido. |
| `1` | Programa con errores léxicos, sintácticos o semánticos. |
| `2` | Error de uso o archivo no encontrado. |

---

## 8. Salida del compilador

Cada ejecución imprime, en orden:

1. Secuencia de tokens.
2. Diagnóstico léxico y sintáctico.
3. AST (si la sintaxis es correcta).
4. Tabla de símbolos y firmas de funciones.
5. Diagnóstico semántico con código, línea, columna y sugerencia.
6. Resultado final.

Ejemplo de un programa inválido:

```text
[ERROR SEMÁNTICO SEM01] Línea 4, columna 5: la variable 'altura' no ha sido declarada
    4 |     altura = 170;
      |     ^
      Sugerencia: Declare la variable antes de usarla.

RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE INVÁLIDO
```

---

## 9. Pruebas y evidencias

```bash
./pruebas/ejecutar_pruebas.sh
```

```powershell
powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
```

Resultado actual:

```text
Total de casos:  63
Aprobados:       63
Fallidos:        0
Válidos:         21
Inválidos:       42
  - semánticos:  20
  - léxicos/sintácticos: 22
```

Los casos cubren los requisitos obligatorios de la fase semántica:

| Caso | Archivo |
|---|---|
| Variable declarada y asignación compatible | `valido_semantico_tipos.lp` |
| Variable no declarada | `invalido_semantico_no_declarada.lp` |
| Declaración duplicada en el mismo ámbito | `invalido_semantico_duplicada.lp` |
| Asignación de texto a `int` | `invalido_semantico_texto_a_int.lp` |
| Operación aritmética con `boolean` | `invalido_semantico_aritmetica_boolean.lp` |
| Condición numérica en `if` / `while` | `invalido_semantico_condicion_numerica.lp` |
| Arreglo con índice no entero | `invalido_semantico_indice_float.lp` |
| Llamada con cantidad o tipos incorrectos | `invalido_semantico_llamada_argumentos.lp`, `invalido_semantico_llamada_tipos.lp` |

Cada archivo de `evidencias/` contiene la ejecución completa de las tres fases
para ese caso. El resumen está en `evidencias/resumen.txt` y la vista
consolidada de un caso válido, un error semántico y un error sintáctico está en
`evidencias/demostracion_fases.txt`.

---

## 10. Documentación

- [Informe técnico (Markdown)](docs/informe-tecnico.md)
- [Informe técnico (Word)](docs/informe-tecnico.docx)
- [Informe técnico (PDF)](docs/informe-tecnico.pdf)
- [Tabla de símbolos](docs/tabla-simbolos.md)
- [Publicación en GitHub en dos partes](docs/publicacion-github.md)
- [Guía de sustentación](docs/guia-sustentacion.md)

El reparto para que los dos integrantes suban su parte sin sobrescribirse está
en [docs/publicacion-github.md](docs/publicacion-github.md): la parte A sube
código y documentación; la parte B sube pruebas y evidencias.

---

## 11. Limitaciones conocidas

- No se ejecuta el programa ni se genera código.
- No se exige que todas las rutas de una función no `void` terminen en
  `return`; solo se valida el tipo de los `return` presentes.
- No existen conversiones explícitas ni literales booleanos (`true`/`false`).
- La recuperación sintáctica es básica (sincronización por `;` y `}`).
- El análisis semántico se ejecuta solo si el análisis léxico y sintáctico
  terminan sin errores.
