#ifndef SEMANTICO_H
#define SEMANTICO_H

#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "Ast.h"

// ---------------------------------------------------------------------------
// Tipo semantico del lenguaje LP.
//
// Un tipo se compone de un tipo base y cero o mas dimensiones de arreglo:
//   int          -> base INT, sin dimensiones
//   float[10]    -> base FLOAT, dimensiones {10}
//   int[2][3]    -> base INT, dimensiones {2, 3}
//
// El ancho se calcula con los tamanos del esquema de referencia:
// char = 1, boolean = 1, int = 4, float = 8.
// ---------------------------------------------------------------------------
struct TipoSem {
    enum class Base { INT, FLOAT, CHAR, BOOLEAN, TEXTO, VOID, DESCONOCIDO };

    Base base = Base::DESCONOCIDO;
    std::vector<int> dimensiones;
    int longitudTexto = 0;  // solo para literales de texto

    bool esDesconocido() const { return base == Base::DESCONOCIDO; }
    bool esVoid() const { return base == Base::VOID; }
    bool esArreglo() const { return !dimensiones.empty(); }
    bool esEscalar() const {
        return !esArreglo() && base != Base::VOID && base != Base::DESCONOCIDO;
    }
    bool esNumerico() const {
        return !esArreglo() &&
               (base == Base::INT || base == Base::FLOAT);
    }
    bool esEntero() const { return !esArreglo() && base == Base::INT; }
    bool esBooleano() const { return !esArreglo() && base == Base::BOOLEAN; }
    bool esTexto() const { return !esArreglo() && base == Base::TEXTO; }

    std::string nombre() const;
    int ancho() const;
    TipoSem elemento() const;
};

std::string nombreBase(TipoSem::Base base);
int anchoBase(TipoSem::Base base);

// Error detectado durante el analisis semantico. El codigo permite clasificar
// el diagnostico (SEM01, SEM02, ...) y se muestra en la salida.
struct ErrorSemantico {
    std::string codigo;
    int linea = 0;
    int columna = 0;
    std::string mensaje;
    std::string pista;
};

// Entrada de la tabla de simbolos. Ademas de los campos del esquema original
// (nombre, tipo, ancho, offset y contexto) se agregan los campos necesarios
// para el analisis semantico: categoria, ambito, nivel, linea, columna y firma.
struct Simbolo {
    std::string nombre;
    TipoSem tipo;
    int ancho = 0;
    int offset = 0;
    std::string contexto;   // funcion o "global"
    std::string categoria;  // "funcion", "parametro" o "variable"
    std::string ambito;     // etiqueta del ambito donde se declaro
    int nivel = 0;          // 0 global, 1 funcion, 2+ bloque anidado
    int linea = 0;
    int columna = 0;
    std::string firma;      // solo para funciones
};

struct ParametroFirma {
    std::string nombre;
    TipoSem tipo;
    int linea = 0;
    int columna = 0;
};

struct FuncionFirma {
    std::string nombre;
    TipoSem retorno;
    std::vector<ParametroFirma> parametros;
    bool esMain = false;
    int linea = 0;
    int columna = 0;
    const AstNodo* nodo = nullptr;
};

// Analizador semantico del lenguaje LP. Recorre el AST construido por el
// parser en dos pasadas:
//   1. registra las firmas de las funciones (permite llamadas adelantadas);
//   2. analiza parametros, declaraciones, comandos y expresiones.
class AnalizadorSemantico {
public:
    explicit AnalizadorSemantico(const AstNodo& programa);

    bool analizar();

    const std::vector<Simbolo>& obtenerSimbolos() const { return simbolos; }
    const std::vector<ErrorSemantico>& obtenerErrores() const { return errores; }
    const std::vector<FuncionFirma>& obtenerFunciones() const { return funciones; }

    void imprimirTabla(std::ostream& salida) const;
    void imprimirFirmas(std::ostream& salida) const;

private:
    struct Ambito {
        int id = 0;
        std::string etiqueta;
        int nivel = 0;
        std::string contexto;
        std::map<std::string, std::size_t> indices;
    };

    const AstNodo& programa;

    std::vector<Simbolo> simbolos;
    std::vector<FuncionFirma> funciones;
    std::map<std::string, std::size_t> indiceFunciones;
    std::vector<ErrorSemantico> errores;
    std::vector<Ambito> pilaAmbitos;

    int siguienteIdAmbito = 0;
    int contadorBloques = 0;
    int offsetActual = 0;
    std::string contextoActual;
    const FuncionFirma* funcionActual = nullptr;
    bool esMainActual = false;

    // --- Registro de firmas ------------------------------------------------
    void registrarFirmas();
    void registrarFuncion(const AstNodo& nodo);
    void registrarPrincipal(const AstNodo& nodo);

    // --- Recorrido del AST --------------------------------------------------
    void analizarCuerpoFuncion(const FuncionFirma& firma);
    void analizarPrincipal(const FuncionFirma& firma);
    void analizarBloque(const AstNodo& bloque, bool crearAmbito);

    void analizarDeclaracion(const AstNodo& declaracion);
    void analizarComando(const AstNodo& comando);
    void analizarAsignacion(const AstNodo& comando);
    void analizarSeleccion(const AstNodo& comando);
    void analizarMientras(const AstNodo& comando);
    void analizarLectura(const AstNodo& comando);
    void analizarEscritura(const AstNodo& comando);
    void analizarRetorno(const AstNodo& comando);

    TipoSem analizarExpresion(const AstNodo& expresion);
    TipoSem analizarIdentificador(const AstNodo& expresion);
    TipoSem analizarAccesoArreglo(const AstNodo& expresion);
    TipoSem analizarLlamada(const AstNodo& llamada, bool usadoComoValor);
    TipoSem analizarBinaria(const AstNodo& expresion);
    TipoSem analizarUnaria(const AstNodo& expresion);

    // --- Ambitos y tabla de simbolos ---------------------------------------
    void entrarAmbito(const std::string& etiqueta, int nivel,
                      const std::string& contexto);
    void salirAmbito();
    bool declarar(const std::string& nombre, const TipoSem& tipo,
                  const std::string& categoria, int linea, int columna);
    const Simbolo* buscarVariable(const std::string& nombre) const;
    const FuncionFirma* buscarFuncion(const std::string& nombre) const;

    // --- Utilidades ---------------------------------------------------------
    TipoSem tipoDesdeCadena(const std::string& texto, int linea, int columna,
                            bool permitirVoid);
    bool esAsignable(const TipoSem& destino, const TipoSem& origen) const;
    bool sonComparables(const TipoSem& izquierda,
                        const TipoSem& derecha) const;
    std::string firmaDe(const FuncionFirma& funcion) const;
    void reportar(const std::string& codigo, int linea, int columna,
                  const std::string& mensaje, const std::string& pista = "");
};

#endif  // SEMANTICO_H
