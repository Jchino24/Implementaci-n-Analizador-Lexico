# Guía de sustentación — Fase 3: analizador semántico

## 1. Flujo que se debe explicar

```text
main.cpp
  -> Parser(ruta)
     -> Lexer::getNextToken()          (fase léxica)
     -> analizar()
        -> reconocerPrograma()         (fase sintáctica)
        -> AST con línea/columna
  -> AnalizadorSemantico(ast)
     -> registrarFirmas()              (1.ª pasada)
     -> analizarCuerpoFuncion()        (2.ª pasada)
     -> analizarPrincipal()
     -> tabla de símbolos + errores
```

El parser **no lee caracteres**: consume tokens del lexer. El analizador
semántico **no vuelve a leer el archivo**: recorre el AST. Las líneas del
archivo solo se usan para mostrar el fragmento y el caret de los errores.

## 2. Qué explicar de cada fase

### Fase léxica

- Convierte caracteres en tokens.
- Reconoce identificadores, enteros, decimales, textos, operadores, comentarios
  `//` y palabras reservadas.
- Cada token guarda lexema, línea y columna.
- Errores: carácter no reconocido y texto sin comilla de cierre.

### Fase sintáctica

- Una función por no terminal (`reconocerPrograma`, `reconocerBloque`,
  `reconocerComando`, `reconocerExpresion`, etc.).
- Descenso recursivo con un token de lookahead.
- Precedencia por niveles: `||`, `&&`, relacionales, aditivas,
  multiplicativas, factor.
- AST genérico (`tipo`, `valor`, `linea`, `columna`, `hijos`).
- Recuperación con `sincronizar()` hasta `;` o `}`.
- Se agregaron `linea` y `columna` a los nodos para que la fase semántica
  pueda ubicar los errores.

### Fase semántica

- **Dos pasadas:** primero firmas de funciones (permite llamadas adelantadas y
  recursión); después cuerpos.
- **Tabla de símbolos:** vector de `Simbolo` + pila de ámbitos.
- **Ámbitos:** global (nivel 0), función (nivel 1), bloques anidados (nivel 2+).
- **Búsqueda:** del ámbito más interno al global; el primero gana (shadowing).
- **Duplicados:** solo contra el ámbito actual; el duplicado no se inserta.
- **Offsets:** se reinician al entrar a una función; parámetros primero,
  variables locales después; cada símbolo consume su ancho.
- **Tipos:** base + dimensiones; ancho `char=1`, `boolean=1`, `int=4`,
  `float=8`; arreglo = producto de dimensiones por ancho base.
- **Reglas S1–S10** y códigos `SEM01`–`SEM15`.
- **Conversiones:** `int → float` permitida; `float → int` rechazada.
- **main:** se registra como `void`, pero acepta `return` numérico como código
  de salida (excepción documentada para conservar el ejemplo del curso).

## 3. Demostración sugerida (5–7 minutos)

### 3.1. Compilar

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

En Windows:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### 3.2. Caso válido con funciones y tabla

```bash
./build/analizador casos_de_prueba/valido_semantico_funciones.lp
```

Mostrar:

1. Tokens (fase léxica).
2. AST (fase sintáctica).
3. Tabla de símbolos: `sumar` es función global; `a` y `b` son parámetros con
   offsets 0 y 4; `resultado` es local con offset 8; `mitad` y `mostrar`
   reinician su offset.
4. Firmas: `sumar(int a, int b) -> int`, etc.
5. `RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE VÁLIDO`.

### 3.3. Caso inválido: variable no declarada

```bash
./build/analizador casos_de_prueba/invalido_semantico_no_declarada.lp
```

Mostrar el código `SEM01`, la línea 4, la columna 5, el fragmento y el caret.
Explicar que la tabla solo contiene `main` y `edad`; `altura` no se inserta.

### 3.4. Caso inválido: declaración duplicada

```bash
./build/analizador casos_de_prueba/invalido_semantico_duplicada.lp
```

Mostrar `SEM03`: el segundo `edad` no se inserta y la tabla conserva solo el
primero.

### 3.5. Caso inválido: condición numérica

```bash
./build/analizador casos_de_prueba/invalido_semantico_condicion_numerica.lp
```

Mostrar dos errores `SEM08` (uno en `if` y otro en `while`): el analizador
continúa y reporta ambos.

### 3.6. Suite completa

```bash
./pruebas/ejecutar_pruebas.sh
```

o en Windows:

```powershell
powershell -ExecutionPolicy Bypass -File .\pruebas\ejecutar_pruebas.ps1
```

Mostrar el resumen `63/63` y abrir `evidencias/resumen.txt`.

## 4. Preguntas probables

**¿Dónde se integra el lexer?**
En el constructor de `Parser`: solicita todos los tokens, guarda la secuencia
completa para el reporte y el flujo útil para el análisis.

**¿Cómo se construye el AST?**
Cada función de producción crea un `AstNodo`; las expresiones retornan su nodo
y los comandos/bloques lo agregan al padre. Cada nodo guarda línea y columna.

**¿Por qué dos pasadas?**
La primera registra todas las firmas antes de analizar cuerpos. Así una función
puede llamar a otra declarada después o a sí misma.

**¿Cómo se detecta una variable no declarada?**
`buscarVariable` recorre la pila de ámbitos desde el actual hasta el global. Si
no aparece, se reporta `SEM01`. Si el nombre corresponde a una función, se
reporta `SEM02`.

**¿Cómo se detecta un duplicado?**
Cada ámbito tiene un mapa de nombres. Antes de insertar se consulta ese mapa;
si existe, se reporta `SEM03` y no se inserta.

**¿Cómo se calculan los offsets?**
Al entrar a una función `offset = 0`. Cada parámetro o variable recibe el
offset actual y luego `offset += ancho`. Las funciones usan ancho 0.

**¿Cómo se calcula el ancho de un arreglo?**
Con el producto de las dimensiones por el ancho base. `int[10]` = 40,
`int[2][3]` = 24, `float[2][3]` = 48.

**¿Por qué `int → float` sí y `float → int` no?**
La especificación permite la conversión implícita de `int` a `float` y rechaza
la de `float` a `int` sin conversión explícita. LP no tiene casts, así que se
rechaza.

**¿Qué pasa con `void main() { ... return edad; }`?**
`main` se registra como `void`, pero su `return` numérico se acepta como código
de salida. Es una decisión documentada para conservar el ejemplo del curso. Las
demás funciones `void` rechazan `return` con valor (`SEM12`).

**¿Por qué un texto de un carácter se asigna a `char`?**
Porque LP no tiene literal de carácter con comillas simples. Se define que un
texto de longitud 1 es compatible con `char`; uno de dos o más caracteres es
`texto` y no se asigna a `int`.

**¿Se ejecuta el programa o se genera código?**
No. La etapa termina en el veredicto semántico, la tabla y los diagnósticos.

**¿Qué pruebas cubren los requisitos?**
Los ocho casos obligatorios de la diapositiva 14 están en
`casos_de_prueba/`, con nombres `valido_semantico_*` e
`invalido_semantico_*`. La suite completa tiene 63 casos.

**¿Qué diferencia hay entre error léxico, sintáctico y semántico?**
- Léxico: carácter o token mal formado.
- Sintáctico: la secuencia no sigue la gramática.
- Semántico: la sintaxis es correcta pero no tiene sentido (tipos, ámbitos,
  declaraciones, llamadas).

## 5. Archivos que conviene tener abiertos

| Archivo | Para mostrar |
|---|---|
| `src/Semantico.h` | Estructuras `TipoSem`, `Simbolo`, `FuncionFirma` y API. |
| `src/Semantico.cpp` | Pasadas, ámbitos, reglas y tabla. |
| `src/Ast.h` | Campos `linea` y `columna`. |
| `src/Parser.cpp` | Construcción del AST y posiciones. |
| `src/main.cpp` | Integración y salida de las tres fases. |
| `docs/tabla-simbolos.md` | Campos y ejemplos de la tabla. |
| `docs/informe-tecnico.pdf` | Informe de 7 páginas. |
| `evidencias/resumen.txt` | Resultado 63/63. |

## 6. Reparto sugerido de la exposición

| Parte | Contenido |
|---|---|
| Integrante 1 | Motivación, arquitectura y fase léxica. |
| Integrante 2 | Fase sintáctica, AST y posiciones. |
| Integrante 3 | Tabla de símbolos, ámbitos y offsets. |
| Integrante 4 | Reglas semánticas, pruebas y evidencias. |

Cada integrante debe poder explicar el recorrido completo y ejecutar al menos
un caso válido y uno inválido.

## 7. Publicación en dos partes

El entregable se puede subir en dos commits para que ambos integrantes tengan
un aporte verificable:

| Parte | Archivos | Responsable |
|---|---|---|
| A — Código y documentación | `src/`, `CMakeLists.txt`, `README.md`, `docs/` | Integrante A |
| B — Pruebas y evidencias | `casos_de_prueba/`, `evidencias/`, `pruebas/` | Integrante B (compañero) |

Los comandos, la verificación `63/63` y el manejo de conflictos están en
[`publicacion-github.md`](publicacion-github.md). La parte A se publica
primero; la parte B hace `git pull --rebase` antes de su `push`.
