# Tabla de símbolos del analizador LP

La tabla de símbolos es la estructura central de la fase semántica. Se construye
en dos pasadas sobre el AST:

1. **Firmas:** se registran todas las funciones del programa (nombre, tipo de
   retorno y parámetros) en el ámbito global.
2. **Cuerpos:** se analizan parámetros, declaraciones, comandos y expresiones;
   cada declaración inserta una entrada y actualiza el offset del contexto.

## 1. Campos

| Campo | Tipo | Descripción |
|---|---|---|
| `nombre` | texto | Lexema del identificador. |
| `tipo` | `TipoSem` | Tipo base más dimensiones (`int`, `float[10]`, `int[3][3]`). |
| `ancho` | entero | Tamaño en unidades del esquema. Las funciones usan `0`. |
| `offset` | entero | Desplazamiento dentro del contexto. Las funciones usan `0`. |
| `contexto` | texto | Función propietaria (`main`, `suma`, ...) o `global`. |
| `categoria` | texto | `funcion`, `parametro` o `variable`. |
| `ambito` | texto | Etiqueta del ámbito: `global`, `main`, `main.bloque1`, ... |
| `nivel` | entero | `0` global, `1` función, `2+` bloque anidado. |
| `linea` | entero | Línea de la declaración. |
| `columna` | entero | Columna de la declaración. |
| `firma` | texto | Solo funciones: `nombre(tipos) -> retorno`. |

Los campos `nombre`, `tipo`, `ancho`, `offset` y `contexto` provienen del
esquema de referencia. `categoria`, `ambito`, `nivel`, `linea`, `columna` y
`firma` se agregaron para el análisis semántico: permiten distinguir clases de
símbolos, resolver ámbitos anidados, detectar duplicados y ubicar errores.

## 2. Cálculo del ancho y del offset

Anchos base:

| Tipo | Ancho |
|---|---|
| `char` | 1 |
| `boolean` | 1 |
| `int` | 4 |
| `float` | 8 |

Para un arreglo, el ancho es el producto de sus dimensiones por el ancho base:

```text
int[10]        -> 10 × 4          = 40
int[2][3]      -> 2 × 3 × 4       = 24
float[2][3]    -> 2 × 3 × 8       = 48
char[5]        -> 5 × 1           = 5
```

Actualización:

1. Al entrar a una función, `offset = 0`.
2. Cada parámetro se inserta con el offset actual y luego
   `offset += ancho`.
3. Las variables locales continúan desde el offset acumulado.
4. Los bloques anidados conservan el contexto y el offset de la función;
   al salir del bloque sus símbolos dejan de ser visibles.
5. Una declaración duplicada en el mismo ámbito se reporta (`SEM03`) y **no**
   se inserta, por lo que no consume offset.

## 3. Ejemplo: funciones y parámetros

Programa `casos_de_prueba/valido_semantico_funciones.lp`:

```c
int sumar(int a, int b) {
    int resultado;
    resultado = a + b;
    return resultado;
}

float mitad(float valor) {
    return valor / 2;
}

void mostrar(int valor) {
    println(valor);
}

main() {
    int x;
    float y;
    x = func sumar(4, 6);
    y = func mitad(x);
    func mostrar(x);
}
```

Tabla producida:

| # | Nombre | Tipo | Ancho | Offset | Contexto | Categoría | Ámbito | Nivel | Línea |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `sumar` | `int` | 0 | 0 | `global` | función | `global` | 0 | 1 |
| 2 | `mitad` | `float` | 0 | 0 | `global` | función | `global` | 0 | 7 |
| 3 | `mostrar` | `void` | 0 | 0 | `global` | función | `global` | 0 | 11 |
| 4 | `main` | `void` | 0 | 0 | `global` | función | `global` | 0 | 15 |
| 5 | `a` | `int` | 4 | 0 | `sumar` | parámetro | `sumar` | 1 | 1 |
| 6 | `b` | `int` | 4 | 4 | `sumar` | parámetro | `sumar` | 1 | 1 |
| 7 | `resultado` | `int` | 4 | 8 | `sumar` | variable | `sumar` | 1 | 2 |
| 8 | `valor` | `float` | 8 | 0 | `mitad` | parámetro | `mitad` | 1 | 7 |
| 9 | `valor` | `int` | 4 | 0 | `mostrar` | parámetro | `mostrar` | 1 | 11 |
| 10 | `x` | `int` | 4 | 0 | `main` | variable | `main` | 1 | 16 |
| 11 | `y` | `float` | 8 | 4 | `main` | variable | `main` | 1 | 17 |

Firmas:

```text
sumar(int a, int b) -> int
mitad(float valor) -> float
mostrar(int valor) -> void
main() -> void
```

## 4. Ejemplo: ámbitos anidados y shadowing

Programa `casos_de_prueba/valido_semantico_ambitos.lp`:

```c
main() {
    int x;
    x = 1;
    if (x > 0) {
        int x;
        x = 2;
        println(x);
    }
    while (x < 10) {
        int y;
        y = x;
        println(y);
        x = x + 1;
    }
}
```

Tabla:

| # | Nombre | Tipo | Ancho | Offset | Contexto | Categoría | Ámbito | Nivel | Línea |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `main` | `void` | 0 | 0 | `global` | función | `global` | 0 | 1 |
| 2 | `x` | `int` | 4 | 0 | `main` | variable | `main` | 1 | 2 |
| 3 | `x` | `int` | 4 | 4 | `main` | variable | `main.bloque1` | 2 | 5 |
| 4 | `y` | `int` | 4 | 8 | `main` | variable | `main.bloque2` | 2 | 11 |

El segundo `x` es válido porque pertenece a otro ámbito. Si se declarara dos
veces en `main` (mismo nivel), el analizador reportaría `SEM03`.

## 5. Consulta y duplicados

- La búsqueda de variables recorre los ámbitos desde el más interno hasta el
  global; el primer nombre encontrado gana (shadowing).
- Las funciones viven en un espacio separado y se buscan por nombre.
- Los duplicados se comprueban únicamente contra el ámbito actual, no contra
  los ámbitos padres.
- El nombre de una función no puede redeclararse en el ámbito global.
- Un parámetro y una variable local del mismo nombre en el mismo nivel de
  función producen `SEM03`.
