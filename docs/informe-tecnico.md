# Informe técnico — Compilador del Lenguaje LP

**Fase 3: analizador semántico integrado**

Integrantes: Jose David Choquehuanca Calcina · Jose Carlos Chino Nina

Repositorio: `github.com/Jchino24/Implementaci-n-Analizador-Lexico`

> Versión para entrega: [`informe-tecnico.docx`](informe-tecnico.docx) y
> [`informe-tecnico.pdf`](informe-tecnico.pdf) (7 páginas, Times New Roman y
> tablas con estilo LaTeX/booktabs).

---

## Resumen

Se implementó el analizador semántico del lenguaje LP y se integró con el
analizador léxico y el analizador sintáctico de las fases anteriores. El
compilador reconoce la gramática completa, construye un AST con línea y
columna, y recorre el árbol en dos pasadas: primero registra las firmas de las
funciones y después valida parámetros, declaraciones, comandos, expresiones,
llamadas y retornos. La tabla de símbolos conserva los campos del esquema
(nombre, tipo, ancho, offset y contexto) y agrega categoría, ámbito, nivel,
línea, columna y firma. Se implementaron las reglas S1–S10 y reglas
complementarias de funciones, arreglos y entrada/salida. La suite tiene 63
programas (21 válidos y 42 inválidos, 20 de ellos semánticos) y los 63 casos
pasan; cada ejecución queda registrada en `evidencias/` con las tres fases.

---

## 1. Introducción

La fase léxica produce tokens y la sintáctica verifica la gramática y construye
el AST. Un programa puede ser sintácticamente correcto y tener errores de
sentido: variables no declaradas, redeclaraciones, asignaciones incompatibles,
condiciones no booleanas, índices incorrectos o llamadas mal formadas. El
análisis semántico detecta esos problemas antes de ejecutar o generar código.

Objetivos de la etapa:

- Validar programas LP y determinar tipos de variables, parámetros y
  expresiones.
- Construir, actualizar y consultar la tabla de símbolos.
- Calcular anchos y offsets según el esquema de referencia.
- Detectar errores de declaración, ámbito y compatibilidad sin confundirlos con
  errores léxicos o sintácticos.
- Producir un veredicto y diagnósticos claros, continuando el análisis para
  reportar más de un error cuando sea posible.

El alcance excluye la ejecución del programa y la generación de código máquina.

---

## 2. Arquitectura

```text
archivo .lp
    |
    v
+-----------+   vector<Token>   +-----------+   AST   +-------------+
|   Lexer   | ----------------> |  Parser   | ------> |  Semántico  |
+-----------+                   +-----------+         +-------------+
    |                               |                       |
    v                               v                       v
errores léxicos              errores sintácticos     tabla de símbolos
                                                     errores semánticos
```

| Módulo | Responsabilidad |
|---|---|
| `Token.h/.cpp` | Tipos de token y nombres legibles. |
| `Lexer.h/.cpp` | Caracteres → tokens; comentarios, números, textos, operadores. |
| `Ast.h` | Nodo con `tipo`, `valor`, `linea`, `columna` e `hijos`. |
| `Parser.h/.cpp` | Descenso recursivo, AST, errores y recuperación. |
| `Semantico.h/.cpp` | Tipos, ámbitos, tabla de símbolos y reglas semánticas. |
| `main.cpp` | CLI y reporte de las tres fases. |

El parser reutiliza el lexer: su constructor solicita todos los tokens y
conserva la secuencia completa (para el reporte léxico) y el flujo útil sin
tokens desconocidos. El AST se construye durante el descenso recursivo. Si no
hay errores léxicos ni sintácticos, el analizador semántico recorre el AST. Si
los hay, no se ejecuta la fase semántica porque no existe un AST confiable.

---

## 3. Fase léxica

Se reconocen identificadores, enteros, decimales, textos, palabras reservadas,
operadores y símbolos. Los comentarios `//` se descartan. Cada token guarda
lexema, línea y columna. Los caracteres no reconocidos y los textos sin comilla
de cierre se reportan como errores léxicos.

Ejemplo (`valido_basico.lp`):

```text
#    LEXEMA              TOKEN        LINEA
1    void                VOID         1
2    main                MAIN         1
3    (                   (            1
4    )                   )            1
5    {                   {            1
6    int                 INT          2
7    edad                ID           2
8    ;                   ;            2
Total: 20 tokens
```

---

## 4. Fase sintáctica

El parser es de descenso recursivo con un token de lookahead. Cada no terminal
de la gramática LL(1) tiene una función propia. Las expresiones respetan la
precedencia con niveles `|| → && → relacionales → aditivas → multiplicativas →
factor`. La recuperación avanza hasta `;` o `}` para reportar más de un error
cuando es viable.

El AST es genérico. Los nodos principales son `Programa`, `Funcion`,
`Principal`, `Bloque`, `Declaracion`, `Variable`, `Parametro`, `Asignacion`,
`If`, `While`, `Llamada`, `Retorno`, `Lectura`, `Escritura`, `Binaria`,
`Unaria`, `Literal`, `Texto`, `Identificador` y `AccesoArreglo`. Se agregaron
`linea` y `columna`, propagadas desde el token que origina el nodo; son la base
de los diagnósticos semánticos.

Fragmento del AST de `valido_semantico_funciones.lp`:

```text
Programa
  Funcion: sumar
    TipoRetorno: int
    Parametros
      Parametro: a
        Tipo: int
      Parametro: b
        Tipo: int
    Bloque
      Declaracion: int
        Variable: resultado
      Asignacion: resultado
        Binaria: +
          Identificador: a
          Identificador: b
      Retorno
        Identificador: resultado
```

---

## 5. Fase semántica

### 5.1. Atributos incorporados

| Atributo | Representación | Uso |
|---|---|---|
| `type` | `TipoSem` (base + dimensiones) | Tipo de variables, parámetros, expresiones y retornos. |
| `width` | `TipoSem::ancho()` | Tamaño en unidades; base del offset. |
| `context` | `contextoActual`, `Simbolo::contexto` | Función propietaria o `global`. |
| `offset` | `offsetActual`, `Simbolo::offset` | Desplazamiento acumulado. |
| `lexval` | `AstNodo::valor` | Nombre, operador o literal. |
| `linea/columna` | `AstNodo::linea/columna` | Ubicación de diagnósticos. |
| `categoria` | `Simbolo::categoria` | Función, parámetro o variable. |
| `ambito/nivel` | `Simbolo::ambito/nivel` | Ámbitos y duplicados. |
| `firma` | `Simbolo::firma` | Tipos de parámetros y retorno. |

`type` y `width` son atributos sintetizados; `context` y `offset` son heredados
y se mantienen durante el recorrido. La implementación conserva su significado
y agrega ubicación y clasificación.

### 5.2. Tabla de símbolos

Se implementa con un vector de `Simbolo` en orden de inserción y una pila de
ámbitos. Cada ámbito guarda identificador, etiqueta, nivel, contexto y un mapa
de nombre a índice. La búsqueda recorre la pila del ámbito más interno al
global; el primer nombre encontrado gana (shadowing). Las funciones se buscan
en un mapa separado.

| Campo | Descripción |
|---|---|
| `nombre` | Lexema. |
| `tipo` | `int`, `float[10]`, `int[3][3]`, etc. |
| `ancho` | Unidades del esquema; funciones usan 0. |
| `offset` | Desplazamiento en el contexto; funciones usan 0. |
| `contexto` | Función (`main`, `suma`, ...) o `global`. |
| `categoria` | `funcion`, `parametro`, `variable`. |
| `ambito` | `global`, `main`, `main.bloque1`, ... |
| `nivel` | 0 global, 1 función, 2+ bloque. |
| `linea/columna` | Ubicación de la declaración. |
| `firma` | `suma(int a, int b) -> int`. |

Actualización:

1. Al entrar a una función se crea su ámbito y `offset = 0`.
2. Cada parámetro se inserta con el offset actual y luego el offset aumenta en
   su ancho.
3. Las variables locales continúan después de los parámetros.
4. Los bloques anidados crean un ámbito nuevo, conservan el contexto y usan
   offsets consecutivos dentro de la misma función.
5. Un duplicado en el mismo ámbito se reporta (`SEM03`) y no se inserta.

Ejemplo (`valido_semantico_funciones.lp`):

```text
#   NOMBRE      TIPO     ANCHO  OFFSET  CONTEXTO  CATEGORIA  AMBITO   NIVEL LINEA
1   sumar       int      0      0       global    funcion    global   0     1
2   mitad       float    0      0       global    funcion    global   0     7
3   mostrar     void     0      0       global    funcion    global   0     11
4   main        void     0      0       global    funcion    global   0     15
5   a           int      4      0       sumar     parametro  sumar    1     1
6   b           int      4      4       sumar     parametro  sumar    1     1
7   resultado   int      4      8       sumar     variable   sumar    1     2
8   valor       float    8      0       mitad     parametro  mitad    1     7
9   valor       int      4      0       mostrar   parametro  mostrar  1     11
10  x           int      4      0       main      variable   main     1     16
11  y           float    8      4       main      variable   main     1     17
```

### 5.3. Tipos, anchos y compatibilidad

| Tipo base | Ancho |
|---|---|
| `char` | 1 |
| `boolean` | 1 |
| `int` | 4 |
| `float` | 8 |

El ancho de un arreglo es el producto de dimensiones por el ancho base:
`int[10] = 40`, `int[2][3] = 24`, `float[2][3] = 48`. Las dimensiones deben ser
enteras y mayores que cero.

Reglas de compatibilidad:

- `int → float` es la única conversión implícita.
- `float → int` se rechaza: requiere conversión explícita, inexistente en LP.
- Un literal de texto de un carácter (`"A"`) es `char`; uno de dos o más
  caracteres es `texto` y no se asigna a `int`.
- Los arreglos solo son compatibles si coinciden base y dimensiones.
- Para asignar, `scanf` o `println` se exige un elemento escalar completamente
  indexado.
- `main` se registra como `void`, pero su `return` numérico se acepta como
  código de salida; las demás funciones `void` rechazan `return` con valor.

### 5.4. Reglas implementadas

| Regla | Código | Verificación |
|---|---|---|
| S1. Variable declarada | `SEM01` | Búsqueda en ámbitos visibles. |
| S2. Sin duplicados | `SEM03` | Funciones, parámetros y variables. |
| S3. Asignación compatible | `SEM04` | `int → float`; se rechaza `float → int`, texto → numérico, etc. |
| S4. Aritmética numérica | `SEM05` | `+ - * / %` con `int` o `float`. |
| S5. Lógica booleana | `SEM06` | `&&`, `\|\|`, `!`. |
| S6. Comparaciones compatibles | `SEM07` | Producen `boolean`; orden numérico o `char`. |
| S7. Condiciones booleanas | `SEM08` | `if` y `while`. |
| S8. Índices enteros | `SEM09` | Solo `int`. |
| S9. Llamadas correctas | `SEM11` | Función, cantidad y tipos. |
| S10. `return` compatible | `SEM12` | Tipo del valor vs. retorno. |

Reglas complementarias: `SEM02` (función usada como variable o viceversa),
`SEM10` (mal uso de arreglos), `SEM13` (tipo o dimensión inválida), `SEM14`
(función `void` usada como valor) y `SEM15` (`scanf`/`println` inválidos).

Cada error incluye código, línea, columna, mensaje y sugerencia. Ejemplo:

```text
[ERROR SEMÁNTICO SEM01] Línea 4, columna 5: la variable 'altura' no ha sido declarada
    4 |     altura = 170;
      |     ^
      Sugerencia: Declare la variable antes de usarla.

RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE INVÁLIDO
```

### 5.5. Decisiones de implementación

- `main`: `return` numérico permitido como código de salida; `void` estricto en
  las demás funciones.
- `%` acepta operandos numéricos, según S4.
- Texto de un carácter se trata como `char`.
- Las firmas se registran antes de los cuerpos: llamadas adelantadas y
  recursión.
- Si falla el análisis léxico o sintáctico, no se ejecuta el semántico.

---

## 6. Integración y salida

La CLI recibe un único `.lp`. La salida muestra tokens, diagnóstico léxico y
sintáctico, AST, tabla de símbolos, firmas, diagnóstico semántico y resultado
final. Códigos de salida: `0` válido, `1` con errores, `2` error de uso o
archivo.

---

## 7. Pruebas y resultados

La suite incluye los 35 casos de las fases anteriores (dos de ellos ajustados
para ser semánticamente válidos) y 28 casos nuevos. Total: 63 programas, 21
válidos y 42 inválidos (20 semánticos y 22 léxicos/sintácticos).

| Categoría | Cantidad |
|---|---|
| Válidos | 21 |
| Inválidos | 42 |
| · semánticos | 20 |
| · léxicos/sintácticos | 22 |
| **Total** | **63 / 63 aprobados** |

Casos obligatorios:

| Caso | Archivo |
|---|---|
| Variable declarada y asignación compatible | `valido_semantico_tipos.lp` |
| Variable no declarada | `invalido_semantico_no_declarada.lp` |
| Declaración duplicada | `invalido_semantico_duplicada.lp` |
| Texto a `int` | `invalido_semantico_texto_a_int.lp` |
| Aritmética con `boolean` | `invalido_semantico_aritmetica_boolean.lp` |
| Condición numérica | `invalido_semantico_condicion_numerica.lp` |
| Índice no entero | `invalido_semantico_indice_float.lp` |
| Llamada incorrecta | `invalido_semantico_llamada_argumentos.lp` / `_tipos.lp` |

Ejecución:

```bash
./pruebas/ejecutar_pruebas.sh
```

```powershell
powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
```

---

## 8. Evidencias

Cada archivo de `evidencias/` contiene la ejecución completa de un caso con las
tres fases. Las evidencias recomendadas son:

| Fase | Archivo |
|---|---|
| Léxica | `evidencias/valido_completo.txt` |
| Sintáctica | `evidencias/valido_semantico_funciones.txt` |
| Semántica válida | `evidencias/valido_semantico_funciones.txt` |
| Semántica inválida | `evidencias/invalido_semantico_no_declarada.txt` |
| Resumen | `evidencias/resumen.txt` |

La tabla de símbolos evidencia el cálculo de offsets: en `sumar`, los
parámetros ocupan 0 y 4, y `resultado` ocupa 8; en `main`, `x` ocupa 0 y `y`
ocupa 4. En `valido_semantico_ambitos.lp` se observa el shadowing: dos `x` en
`main` y `main.bloque1` con offsets 0 y 4, y `y` en `main.bloque2` con offset 8.

---

## 9. Limitaciones y trabajo futuro

- No se ejecuta el programa ni se genera código.
- No se exige que todas las rutas de una función no `void` terminen en
  `return`; solo se valida el tipo de los `return` presentes.
- No hay conversiones explícitas ni literales booleanos `true`/`false`.
- La recuperación sintáctica es básica.
- La gramática no permite asignar a un elemento de arreglo; el análisis sí
  valida lecturas, `scanf` y `println` con índices.

Trabajo futuro: análisis de retorno en todos los caminos, conversiones
explícitas, literales booleanos, plegado de constantes, generación de código de
tres direcciones y pruebas unitarias por regla.

---

## 10. Conclusiones

El compilador de LP quedó integrado de extremo a extremo. Se reutilizan lexer y
parser, el AST transporta posiciones, la tabla de símbolos incorpora tipos,
anchos, offsets, contextos, categorías y ámbitos, y las reglas S1–S10 se
validan con diagnósticos claros. La suite de 63 casos (63/63) y las evidencias
de las tres fases permiten demostrar el funcionamiento y sustentar las
decisiones de diseño.

---

## 11. Distribución del trabajo y publicación en GitHub

Para que los dos integrantes publiquen su avance sin sobrescribirse, el
entregable se divide en dos partes:

| Parte | Archivos / contenido | Responsable |
|---|---|---|
| Parte A — Código y documentación | `src/`, `CMakeLists.txt`, `README.md`, `docs/` | Integrante A |
| Parte B — Pruebas y evidencias | `casos_de_prueba/`, `evidencias/`, `pruebas/` | Integrante B (compañero) |
| Publicación y verificación | `git add`, `commit`, `pull --rebase`, `push` | Ambos |

Pasos para publicar la parte B (compañero):

1. Clonar el repositorio y entrar en la carpeta del proyecto.
2. Copiar `casos_de_prueba/`, `evidencias/` y `pruebas/` desde
   `entrega/para-companero/`.
3. Ejecutar las pruebas y verificar el resumen `63/63`.
4. Ejecutar `git add casos_de_prueba evidencias pruebas` y crear el commit
   `Fase 3: pruebas y evidencias`.
5. Ejecutar `git pull --rebase` y luego `git push`.

El detalle de comandos, verificación y manejo de conflictos está en
[`publicacion-github.md`](publicacion-github.md). La parte A debe publicarse
primero; si la parte B se sube después, `git pull --rebase` evita sobrescribir
los cambios del otro integrante.

---

## Referencias

- Material del curso. *Reglas semánticas del lenguaje LP*.
- Material del curso. *Fase 3: especificaciones del analizador semántico*.
- ISO/IEC 14882:2017 (C++17).
- Documentación de CMake 3.16+.
- Repositorio: `github.com/Jchino24/Implementaci-n-Analizador-Lexico`.
