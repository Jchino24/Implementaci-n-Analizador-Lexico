#include "Semantico.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

// ---------------------------------------------------------------------------
// Tipos
// ---------------------------------------------------------------------------

std::string nombreBase(TipoSem::Base base) {
    switch (base) {
        case TipoSem::Base::INT:        return "int";
        case TipoSem::Base::FLOAT:      return "float";
        case TipoSem::Base::CHAR:       return "char";
        case TipoSem::Base::BOOLEAN:    return "boolean";
        case TipoSem::Base::TEXTO:      return "texto";
        case TipoSem::Base::VOID:       return "void";
        case TipoSem::Base::DESCONOCIDO:return "desconocido";
    }
    return "desconocido";
}

int anchoBase(TipoSem::Base base) {
    switch (base) {
        case TipoSem::Base::INT:    return 4;
        case TipoSem::Base::FLOAT:  return 8;
        case TipoSem::Base::CHAR:   return 1;
        case TipoSem::Base::BOOLEAN:return 1;
        case TipoSem::Base::TEXTO:  return 1;
        case TipoSem::Base::VOID:   return 0;
        case TipoSem::Base::DESCONOCIDO: return 0;
    }
    return 0;
}

std::string TipoSem::nombre() const {
    std::string resultado = nombreBase(base);
    for (const int dimension : dimensiones) {
        resultado += "[" + std::to_string(dimension) + "]";
    }
    return resultado;
}

int TipoSem::ancho() const {
    if (base == Base::DESCONOCIDO || base == Base::VOID) {
        return 0;
    }
    long long total = anchoBase(base);
    if (base == Base::TEXTO && longitudTexto > 0) {
        total = longitudTexto;
    }
    for (const int dimension : dimensiones) {
        if (dimension <= 0) {
            return 0;
        }
        total *= dimension;
        if (total > 100000000LL) {
            return 0;  // evita desbordamiento en el calculo del ancho
        }
    }
    return static_cast<int>(total);
}

TipoSem TipoSem::elemento() const {
    TipoSem resultado = *this;
    if (!resultado.dimensiones.empty()) {
        resultado.dimensiones.erase(resultado.dimensiones.begin());
    }
    return resultado;
}

namespace {

std::string recortar(const std::string& texto, std::size_t maximo) {
    if (texto.size() <= maximo) {
        return texto;
    }
    if (maximo <= 3) {
        return texto.substr(0, maximo);
    }
    return texto.substr(0, maximo - 3) + "...";
}

}  // namespace

// ---------------------------------------------------------------------------
// Construccion y flujo principal
// ---------------------------------------------------------------------------

AnalizadorSemantico::AnalizadorSemantico(const AstNodo& programa)
    : programa(programa) {}

bool AnalizadorSemantico::analizar() {
    if (programa.tipo != "Programa") {
        reportar("SEM00", 1, 1,
                 "el AST no contiene un nodo Programa; no se puede analizar");
        return false;
    }

    entrarAmbito("global", 0, "global");
    registrarFirmas();

    // La segunda pasada analiza los cuerpos. Las firmas ya estan registradas,
    // por lo que una funcion puede llamar a otra declarada mas adelante.
    for (std::size_t i = 0; i < funciones.size(); ++i) {
        if (funciones[i].esMain) {
            analizarPrincipal(funciones[i]);
        } else {
            analizarCuerpoFuncion(funciones[i]);
        }
    }

    salirAmbito();
    return errores.empty();
}

// ---------------------------------------------------------------------------
// Primera pasada: firmas de funciones
// ---------------------------------------------------------------------------

void AnalizadorSemantico::registrarFirmas() {
    for (const AstNodo& hijo : programa.hijos) {
        if (hijo.tipo == "Funcion") {
            registrarFuncion(hijo);
        } else if (hijo.tipo == "Principal") {
            registrarPrincipal(hijo);
        }
    }
}

void AnalizadorSemantico::registrarFuncion(const AstNodo& nodo) {
    if (nodo.hijos.size() < 3) {
        reportar("SEM13", nodo.linea, nodo.columna,
                 "la función '" + nodo.valor + "' está incompleta en el AST");
        return;
    }

    if (indiceFunciones.find(nodo.valor) != indiceFunciones.end()) {
        reportar("SEM03", nodo.linea, nodo.columna,
                 "la función '" + nodo.valor + "' ya fue declarada",
                 "No se permite declarar dos funciones con el mismo nombre.");
        return;
    }

    FuncionFirma firma;
    firma.nombre = nodo.valor;
    firma.nodo = &nodo;
    firma.linea = nodo.linea;
    firma.columna = nodo.columna;

    const AstNodo& tipoRetorno = nodo.hijos[0];
    firma.retorno = tipoDesdeCadena(tipoRetorno.valor, tipoRetorno.linea,
                                    tipoRetorno.columna, true);
    if (firma.retorno.esArreglo()) {
        reportar("SEM13", tipoRetorno.linea, tipoRetorno.columna,
                 "la función '" + nodo.valor +
                     "' no puede retornar un arreglo (" +
                     firma.retorno.nombre() + ")",
                 "Use un tipo base como retorno y devuelva el arreglo por "
                 "parámetro.");
    }

    const AstNodo& parametros = nodo.hijos[1];
    for (const AstNodo& parametro : parametros.hijos) {
        ParametroFirma info;
        info.nombre = parametro.valor;
        info.linea = parametro.linea;
        info.columna = parametro.columna;
        if (parametro.hijos.empty()) {
            info.tipo = TipoSem{};
        } else {
            info.tipo = tipoDesdeCadena(parametro.hijos[0].valor,
                                        parametro.hijos[0].linea,
                                        parametro.hijos[0].columna, false);
        }
        if (info.tipo.esVoid()) {
            reportar("SEM13", info.linea, info.columna,
                     "el parámetro '" + info.nombre +
                         "' no puede ser de tipo void");
        }
        firma.parametros.push_back(info);
    }

    indiceFunciones[firma.nombre] = funciones.size();
    funciones.push_back(firma);

    Simbolo simbolo;
    simbolo.nombre = firma.nombre;
    simbolo.tipo = firma.retorno;
    simbolo.ancho = 0;
    simbolo.offset = 0;
    simbolo.contexto = "global";
    simbolo.categoria = "funcion";
    simbolo.ambito = "global";
    simbolo.nivel = 0;
    simbolo.linea = firma.linea;
    simbolo.columna = firma.columna;
    simbolo.firma = firmaDe(firma);
    simbolos.push_back(simbolo);
    pilaAmbitos[0].indices[simbolo.nombre] = simbolos.size() - 1;
}

void AnalizadorSemantico::registrarPrincipal(const AstNodo& nodo) {
    if (indiceFunciones.find("main") != indiceFunciones.end()) {
        reportar("SEM03", nodo.linea, nodo.columna,
                 "la función 'main' ya fue declarada");
        return;
    }

    FuncionFirma firma;
    firma.nombre = "main";
    firma.esMain = true;
    firma.retorno.base = TipoSem::Base::VOID;
    firma.nodo = &nodo;
    firma.linea = nodo.linea;
    firma.columna = nodo.columna;

    indiceFunciones["main"] = funciones.size();
    funciones.push_back(firma);

    Simbolo simbolo;
    simbolo.nombre = "main";
    simbolo.tipo = firma.retorno;
    simbolo.ancho = 0;
    simbolo.offset = 0;
    simbolo.contexto = "global";
    simbolo.categoria = "funcion";
    simbolo.ambito = "global";
    simbolo.nivel = 0;
    simbolo.linea = firma.linea;
    simbolo.columna = firma.columna;
    simbolo.firma = "main() -> void";
    simbolos.push_back(simbolo);
    pilaAmbitos[0].indices[simbolo.nombre] = simbolos.size() - 1;
}

// ---------------------------------------------------------------------------
// Segunda pasada: cuerpos de funciones y main
// ---------------------------------------------------------------------------

void AnalizadorSemantico::analizarCuerpoFuncion(const FuncionFirma& firma) {
    if (firma.nodo == nullptr || firma.nodo->hijos.size() < 3) {
        return;
    }

    entrarAmbito(firma.nombre, 1, firma.nombre);
    offsetActual = 0;
    funcionActual = &firma;
    esMainActual = false;

    for (const ParametroFirma& parametro : firma.parametros) {
        declarar(parametro.nombre, parametro.tipo, "parametro",
                 parametro.linea, parametro.columna);
    }

    analizarBloque(firma.nodo->hijos[2], false);

    salirAmbito();
    funcionActual = nullptr;
    esMainActual = false;
    offsetActual = 0;
}

void AnalizadorSemantico::analizarPrincipal(const FuncionFirma& firma) {
    if (firma.nodo == nullptr || firma.nodo->hijos.empty()) {
        return;
    }

    entrarAmbito("main", 1, "main");
    offsetActual = 0;
    funcionActual = &firma;
    esMainActual = true;

    analizarBloque(firma.nodo->hijos[0], false);

    salirAmbito();
    funcionActual = nullptr;
    esMainActual = false;
    offsetActual = 0;
}

void AnalizadorSemantico::analizarBloque(const AstNodo& bloque,
                                         bool crearAmbito) {
    if (crearAmbito) {
        const std::string etiqueta = pilaAmbitos.back().etiqueta + ".bloque" +
                                     std::to_string(++contadorBloques);
        entrarAmbito(etiqueta, pilaAmbitos.back().nivel + 1, contextoActual);
    }

    for (const AstNodo& hijo : bloque.hijos) {
        if (hijo.tipo == "Declaracion") {
            analizarDeclaracion(hijo);
        } else {
            analizarComando(hijo);
        }
    }

    if (crearAmbito) {
        salirAmbito();
    }
}

// ---------------------------------------------------------------------------
// Declaraciones y comandos
// ---------------------------------------------------------------------------

void AnalizadorSemantico::analizarDeclaracion(const AstNodo& declaracion) {
    const TipoSem tipo = tipoDesdeCadena(declaracion.valor, declaracion.linea,
                                         declaracion.columna, false);
    for (const AstNodo& variable : declaracion.hijos) {
        if (variable.tipo != "Variable") {
            continue;
        }
        declarar(variable.valor, tipo, "variable", variable.linea,
                 variable.columna);
    }
}

void AnalizadorSemantico::analizarComando(const AstNodo& comando) {
    if (comando.tipo == "Asignacion") {
        analizarAsignacion(comando);
    } else if (comando.tipo == "If") {
        analizarSeleccion(comando);
    } else if (comando.tipo == "While") {
        analizarMientras(comando);
    } else if (comando.tipo == "Llamada") {
        analizarLlamada(comando, false);
    } else if (comando.tipo == "Retorno") {
        analizarRetorno(comando);
    } else if (comando.tipo == "Lectura") {
        analizarLectura(comando);
    } else if (comando.tipo == "Escritura") {
        analizarEscritura(comando);
    }
}

void AnalizadorSemantico::analizarAsignacion(const AstNodo& comando) {
    const Simbolo* destino = buscarVariable(comando.valor);
    TipoSem tipoDestino;

    if (destino == nullptr) {
        if (buscarFuncion(comando.valor) != nullptr) {
            reportar("SEM02", comando.linea, comando.columna,
                     "la función '" + comando.valor +
                         "' no es una variable asignable",
                     "Para llamar a la función use: func " + comando.valor +
                         "(...);");
        } else {
            reportar("SEM01", comando.linea, comando.columna,
                     "la variable '" + comando.valor +
                         "' no ha sido declarada",
                     "Declare la variable antes de usarla.");
        }
    } else {
        tipoDestino = destino->tipo;
        if (tipoDestino.esArreglo()) {
            reportar("SEM10", comando.linea, comando.columna,
                     "no se puede asignar a '" + comando.valor +
                         "' sin indicar un índice; su tipo es " +
                         tipoDestino.nombre(),
                     "La gramática solo permite asignar variables escalares.");
        }
    }

    if (comando.hijos.empty()) {
        return;
    }
    const AstNodo& expresion = comando.hijos[0];
    const TipoSem tipoOrigen = analizarExpresion(expresion);

    if (destino == nullptr || tipoDestino.esArreglo() ||
        tipoDestino.esDesconocido() || tipoOrigen.esVoid() ||
        tipoOrigen.esDesconocido()) {
        return;
    }

    if (!esAsignable(tipoDestino, tipoOrigen)) {
        reportar("SEM04", expresion.linea, expresion.columna,
                 "no se puede asignar un valor de tipo '" +
                     tipoOrigen.nombre() + "' a la variable '" +
                     comando.valor + "' de tipo '" + tipoDestino.nombre() +
                     "'",
                 "Solo se permite la conversión implícita de int a float.");
    }
}

void AnalizadorSemantico::analizarSeleccion(const AstNodo& comando) {
    if (comando.hijos.empty() || comando.hijos[0].hijos.empty()) {
        return;
    }

    const AstNodo& condicion = comando.hijos[0].hijos[0];
    const TipoSem tipo = analizarExpresion(condicion);
    if (!tipo.esDesconocido() && !tipo.esBooleano()) {
        reportar("SEM08", condicion.linea, condicion.columna,
                 "la condición de 'if' debe ser de tipo boolean; se obtuvo '" +
                     tipo.nombre() + "'",
                 "Use una comparación, por ejemplo: if (edad > 18).");
    }

    for (std::size_t i = 1; i < comando.hijos.size(); ++i) {
        const AstNodo& rama = comando.hijos[i];
        if (!rama.hijos.empty()) {
            analizarBloque(rama.hijos[0], true);
        }
    }
}

void AnalizadorSemantico::analizarMientras(const AstNodo& comando) {
    if (comando.hijos.empty() || comando.hijos[0].hijos.empty()) {
        return;
    }

    const AstNodo& condicion = comando.hijos[0].hijos[0];
    const TipoSem tipo = analizarExpresion(condicion);
    if (!tipo.esDesconocido() && !tipo.esBooleano()) {
        reportar("SEM08", condicion.linea, condicion.columna,
                 "la condición de 'while' debe ser de tipo boolean; se obtuvo '" +
                     tipo.nombre() + "'",
                 "Use una comparación, por ejemplo: while (i < 10).");
    }

    if (comando.hijos.size() > 1 && !comando.hijos[1].hijos.empty()) {
        analizarBloque(comando.hijos[1].hijos[0], true);
    }
}

void AnalizadorSemantico::analizarLectura(const AstNodo& comando) {
    for (const AstNodo& termino : comando.hijos) {
        if (termino.tipo == "Identificador") {
            const Simbolo* simbolo = buscarVariable(termino.valor);
            if (simbolo == nullptr) {
                if (buscarFuncion(termino.valor) != nullptr) {
                    reportar("SEM02", termino.linea, termino.columna,
                             "la función '" + termino.valor +
                                 "' no es una variable de lectura");
                } else {
                    reportar("SEM01", termino.linea, termino.columna,
                             "la variable '" + termino.valor +
                                 "' no ha sido declarada",
                             "scanf necesita una variable declarada.");
                }
                continue;
            }
            if (simbolo->tipo.esArreglo()) {
                reportar("SEM15", termino.linea, termino.columna,
                         "scanf requiere un elemento escalar; '" +
                             termino.valor + "' es un arreglo de tipo '" +
                             simbolo->tipo.nombre() + "'",
                         "Indique un índice, por ejemplo: scanf(" +
                             termino.valor + "[0]);");
            }
        } else if (termino.tipo == "AccesoArreglo") {
            const TipoSem tipo = analizarAccesoArreglo(termino);
            if (!tipo.esDesconocido() && !tipo.esEscalar()) {
                reportar("SEM15", termino.linea, termino.columna,
                         "scanf requiere un elemento escalar; '" +
                             termino.valor + "' sigue siendo un arreglo",
                         "Indique todos los índices del arreglo.");
            }
        } else {
            reportar("SEM15", termino.linea, termino.columna,
                     "scanf solo admite variables como destino");
        }
    }
}

void AnalizadorSemantico::analizarEscritura(const AstNodo& comando) {
    for (const AstNodo& termino : comando.hijos) {
        if (termino.tipo == "Identificador") {
            const Simbolo* simbolo = buscarVariable(termino.valor);
            if (simbolo == nullptr) {
                if (buscarFuncion(termino.valor) != nullptr) {
                    reportar("SEM02", termino.linea, termino.columna,
                             "la función '" + termino.valor +
                                 "' no es una variable imprimible");
                } else {
                    reportar("SEM01", termino.linea, termino.columna,
                             "la variable '" + termino.valor +
                                 "' no ha sido declarada",
                             "println necesita una variable declarada.");
                }
            } else if (simbolo->tipo.esArreglo()) {
                reportar("SEM15", termino.linea, termino.columna,
                         "no se puede imprimir el arreglo completo '" +
                             termino.valor + "'; su tipo es '" +
                             simbolo->tipo.nombre() + "'",
                         "Imprima un elemento con índice, por ejemplo: " +
                             termino.valor + "[0].");
            }
        } else if (termino.tipo == "AccesoArreglo") {
            const TipoSem tipo = analizarAccesoArreglo(termino);
            if (!tipo.esDesconocido() && !tipo.esEscalar()) {
                reportar("SEM15", termino.linea, termino.columna,
                         "println requiere un valor escalar; '" +
                             termino.valor + "' sigue siendo un arreglo",
                         "Indique todos los índices del arreglo.");
            }
        }
        // Literal y Texto son terminos validos de println.
    }
}

void AnalizadorSemantico::analizarRetorno(const AstNodo& comando) {
    if (comando.hijos.empty()) {
        return;
    }
    if (funcionActual == nullptr) {
        reportar("SEM12", comando.linea, comando.columna,
                 "'return' solo puede aparecer dentro de una función");
        return;
    }

    const AstNodo& expresion = comando.hijos[0];
    const TipoSem tipo = analizarExpresion(expresion);

    // main se modela con retorno int para el valor de salida, aunque su firma
    // sea void. Asi el ejemplo del curso (void main con return edad) sigue
    // siendo valido y el resto de funciones void se validan estrictamente.
    if (esMainActual) {
        if (!tipo.esDesconocido() && !tipo.esVoid() && !tipo.esNumerico()) {
            reportar("SEM12", expresion.linea, expresion.columna,
                     "el valor de retorno de main debe ser numérico; se obtuvo '" +
                         tipo.nombre() + "'");
        }
        return;
    }

    if (funcionActual->retorno.esVoid()) {
        reportar("SEM12", comando.linea, comando.columna,
                 "la función void '" + funcionActual->nombre +
                     "' no puede retornar un valor",
                 "Una función void no debe usar 'return' con expresión.");
        return;
    }

    if (tipo.esVoid() || tipo.esDesconocido()) {
        return;
    }

    if (!esAsignable(funcionActual->retorno, tipo)) {
        reportar("SEM12", expresion.linea, expresion.columna,
                 "el valor de 'return' de tipo '" + tipo.nombre() +
                     "' no es compatible con el tipo de retorno '" +
                     funcionActual->retorno.nombre() + "' de la función '" +
                     funcionActual->nombre + "'",
                 "Solo se permite la conversión implícita de int a float.");
    }
}

// ---------------------------------------------------------------------------
// Expresiones
// ---------------------------------------------------------------------------

TipoSem AnalizadorSemantico::analizarExpresion(const AstNodo& expresion) {
    if (expresion.tipo == "Identificador") {
        return analizarIdentificador(expresion);
    }
    if (expresion.tipo == "AccesoArreglo") {
        return analizarAccesoArreglo(expresion);
    }
    if (expresion.tipo == "Llamada") {
        return analizarLlamada(expresion, true);
    }
    if (expresion.tipo == "Binaria") {
        return analizarBinaria(expresion);
    }
    if (expresion.tipo == "Unaria") {
        return analizarUnaria(expresion);
    }
    if (expresion.tipo == "Literal") {
        TipoSem tipo;
        tipo.base = expresion.valor.find('.') == std::string::npos
                        ? TipoSem::Base::INT
                        : TipoSem::Base::FLOAT;
        return tipo;
    }
    if (expresion.tipo == "Texto") {
        TipoSem tipo;
        if (expresion.valor.size() == 1) {
            // Un literal de un solo caracter se considera char.
            tipo.base = TipoSem::Base::CHAR;
        } else {
            tipo.base = TipoSem::Base::TEXTO;
            tipo.longitudTexto = static_cast<int>(expresion.valor.size());
        }
        return tipo;
    }

    return TipoSem{};
}

TipoSem AnalizadorSemantico::analizarIdentificador(
    const AstNodo& expresion) {
    const Simbolo* simbolo = buscarVariable(expresion.valor);
    if (simbolo != nullptr) {
        return simbolo->tipo;
    }

    if (buscarFuncion(expresion.valor) != nullptr) {
        reportar("SEM02", expresion.linea, expresion.columna,
                 "la función '" + expresion.valor +
                     "' no puede usarse como variable",
                 "Para llamarla use: func " + expresion.valor + "(...);");
    } else {
        reportar("SEM01", expresion.linea, expresion.columna,
                 "la variable '" + expresion.valor +
                     "' no ha sido declarada",
                 "Declare la variable antes de usarla.");
    }
    return TipoSem{};
}

TipoSem AnalizadorSemantico::analizarAccesoArreglo(
    const AstNodo& expresion) {
    const Simbolo* simbolo = buscarVariable(expresion.valor);
    if (simbolo == nullptr) {
        if (buscarFuncion(expresion.valor) != nullptr) {
            reportar("SEM02", expresion.linea, expresion.columna,
                     "la función '" + expresion.valor +
                         "' no puede indexarse como un arreglo");
        } else {
            reportar("SEM01", expresion.linea, expresion.columna,
                     "la variable '" + expresion.valor +
                         "' no ha sido declarada");
        }
        return TipoSem{};
    }

    const TipoSem tipoBase = simbolo->tipo;
    if (!tipoBase.esArreglo()) {
        reportar("SEM10", expresion.linea, expresion.columna,
                 "la variable '" + expresion.valor +
                     "' no es un arreglo; su tipo es '" +
                     tipoBase.nombre() + "'");
        return TipoSem{};
    }

    for (const AstNodo& indice : expresion.hijos) {
        const TipoSem tipoIndice = analizarExpresion(indice);
        if (!tipoIndice.esDesconocido() && !tipoIndice.esEntero()) {
            reportar("SEM09", indice.linea, indice.columna,
                     "el índice del arreglo '" + expresion.valor +
                         "' debe ser una expresión entera; se obtuvo '" +
                         tipoIndice.nombre() + "'",
                     "Los índices solo admiten valores de tipo int.");
        }
    }

    const std::size_t usados = expresion.hijos.size();
    if (usados > tipoBase.dimensiones.size()) {
        reportar("SEM10", expresion.linea, expresion.columna,
                 "se aplicaron " + std::to_string(usados) +
                     " índices al arreglo '" + expresion.valor +
                     "', que tiene " +
                     std::to_string(tipoBase.dimensiones.size()) +
                     " dimensión(es)");
        return TipoSem{};
    }

    TipoSem resultado = tipoBase;
    resultado.dimensiones.erase(resultado.dimensiones.begin(),
                                resultado.dimensiones.begin() +
                                    static_cast<std::ptrdiff_t>(usados));
    return resultado;
}

TipoSem AnalizadorSemantico::analizarLlamada(const AstNodo& llamada,
                                             bool usadoComoValor) {
    const FuncionFirma* firma = buscarFuncion(llamada.valor);
    if (firma == nullptr) {
        if (buscarVariable(llamada.valor) != nullptr) {
            reportar("SEM11", llamada.linea, llamada.columna,
                     "la variable '" + llamada.valor +
                         "' no es una función y no puede llamarse");
        } else {
            reportar("SEM11", llamada.linea, llamada.columna,
                     "la función '" + llamada.valor +
                         "' no ha sido declarada",
                     "Declare la función antes de main o revise el nombre.");
        }
        for (const AstNodo& argumento : llamada.hijos) {
            analizarExpresion(argumento);
        }
        return TipoSem{};
    }

    const std::size_t recibidos = llamada.hijos.size();
    const std::size_t esperados = firma->parametros.size();
    if (recibidos != esperados) {
        reportar("SEM11", llamada.linea, llamada.columna,
                 "la función '" + llamada.valor + "' espera " +
                     std::to_string(esperados) + " argumento(s) y recibió " +
                     std::to_string(recibidos),
                 "Revise la cantidad de argumentos de la llamada.");
    }

    const std::size_t comparar = std::min(recibidos, esperados);
    for (std::size_t i = 0; i < recibidos; ++i) {
        const TipoSem tipoArgumento = analizarExpresion(llamada.hijos[i]);
        if (i >= comparar) {
            continue;
        }
        const TipoSem& tipoParametro = firma->parametros[i].tipo;
        if (!tipoArgumento.esDesconocido() &&
            !esAsignable(tipoParametro, tipoArgumento)) {
            reportar("SEM11", llamada.hijos[i].linea,
                     llamada.hijos[i].columna,
                     "el argumento " + std::to_string(i + 1) + " de '" +
                         llamada.valor + "' debe ser de tipo '" +
                         tipoParametro.nombre() + "'; se obtuvo '" +
                         tipoArgumento.nombre() + "'",
                     "Solo se permite la conversión implícita de int a float.");
        }
    }

    if (usadoComoValor && firma->retorno.esVoid()) {
        reportar("SEM14", llamada.linea, llamada.columna,
                 "la función '" + llamada.valor +
                     "' es void y no devuelve un valor",
                 "Use la llamada como comando: func " + llamada.valor + "(...);");
        return TipoSem{};
    }

    return firma->retorno;
}

TipoSem AnalizadorSemantico::analizarBinaria(const AstNodo& expresion) {
    if (expresion.hijos.size() < 2) {
        return TipoSem{};
    }

    const TipoSem izquierda = analizarExpresion(expresion.hijos[0]);
    const TipoSem derecha = analizarExpresion(expresion.hijos[1]);
    const std::string& operador = expresion.valor;

    const bool esLogico = operador == "&&" || operador == "||";
    const bool esAritmetico = operador == "+" || operador == "-" ||
                              operador == "*" || operador == "/" ||
                              operador == "%";
    const bool esOrden = operador == "<" || operador == "<=" ||
                         operador == ">" || operador == ">=";
    const bool esIgualdad = operador == "==" || operador == "!=";

    if (esLogico) {
        bool valido = true;
        if (!izquierda.esDesconocido() && !izquierda.esBooleano()) {
            reportar("SEM06", expresion.hijos[0].linea,
                     expresion.hijos[0].columna,
                     "el operador '" + operador +
                         "' requiere operandos boolean; el izquierdo es '" +
                         izquierda.nombre() + "'");
            valido = false;
        }
        if (!derecha.esDesconocido() && !derecha.esBooleano()) {
            reportar("SEM06", expresion.hijos[1].linea,
                     expresion.hijos[1].columna,
                     "el operador '" + operador +
                         "' requiere operandos boolean; el derecho es '" +
                         derecha.nombre() + "'");
            valido = false;
        }
        if (!valido) {
            return TipoSem{};
        }
        TipoSem resultado;
        resultado.base = TipoSem::Base::BOOLEAN;
        return resultado;
    }

    if (esAritmetico) {
        bool valido = true;
        if (!izquierda.esDesconocido() && !izquierda.esNumerico()) {
            reportar("SEM05", expresion.hijos[0].linea,
                     expresion.hijos[0].columna,
                     "el operador '" + operador +
                         "' requiere operandos numéricos; el izquierdo es '" +
                         izquierda.nombre() + "'");
            valido = false;
        }
        if (!derecha.esDesconocido() && !derecha.esNumerico()) {
            reportar("SEM05", expresion.hijos[1].linea,
                     expresion.hijos[1].columna,
                     "el operador '" + operador +
                         "' requiere operandos numéricos; el derecho es '" +
                         derecha.nombre() + "'");
            valido = false;
        }
        if (!valido) {
            return TipoSem{};
        }
        TipoSem resultado;
        resultado.base = (izquierda.base == TipoSem::Base::FLOAT ||
                          derecha.base == TipoSem::Base::FLOAT)
                             ? TipoSem::Base::FLOAT
                             : TipoSem::Base::INT;
        return resultado;
    }

    if (esOrden || esIgualdad) {
        const bool ordenNumerico =
            izquierda.esNumerico() && derecha.esNumerico();
        const bool ordenCaracteres =
            izquierda.esEscalar() && derecha.esEscalar() &&
            izquierda.base == TipoSem::Base::CHAR &&
            derecha.base == TipoSem::Base::CHAR;

        if (esOrden && !ordenNumerico && !ordenCaracteres) {
            reportar("SEM07", expresion.linea, expresion.columna,
                     "la comparación '" + operador +
                         "' requiere operandos numéricos o char; se obtuvo '" +
                         izquierda.nombre() + "' y '" + derecha.nombre() +
                         "'");
        } else if (esIgualdad && !sonComparables(izquierda, derecha)) {
            reportar("SEM07", expresion.linea, expresion.columna,
                     "no se pueden comparar valores de tipo '" +
                         izquierda.nombre() + "' y '" + derecha.nombre() +
                         "' con '" + operador + "'");
        }
        TipoSem resultado;
        resultado.base = TipoSem::Base::BOOLEAN;
        return resultado;
    }

    return TipoSem{};
}

TipoSem AnalizadorSemantico::analizarUnaria(const AstNodo& expresion) {
    if (expresion.hijos.empty()) {
        return TipoSem{};
    }

    const TipoSem operando = analizarExpresion(expresion.hijos[0]);
    if (expresion.valor == "!") {
        if (!operando.esDesconocido() && !operando.esBooleano()) {
            reportar("SEM06", expresion.hijos[0].linea,
                     expresion.hijos[0].columna,
                     "el operador '!' requiere un operando boolean; se obtuvo '" +
                         operando.nombre() + "'");
        }
        TipoSem resultado;
        resultado.base = TipoSem::Base::BOOLEAN;
        return resultado;
    }

    if (expresion.valor == "+" || expresion.valor == "-") {
        if (!operando.esDesconocido() && !operando.esNumerico()) {
            reportar("SEM05", expresion.hijos[0].linea,
                     expresion.hijos[0].columna,
                     "el operador unario '" + expresion.valor +
                         "' requiere un operando numérico; se obtuvo '" +
                         operando.nombre() + "'");
        }
        return operando;
    }

    return TipoSem{};
}

// ---------------------------------------------------------------------------
// Ambitos y tabla de simbolos
// ---------------------------------------------------------------------------

void AnalizadorSemantico::entrarAmbito(const std::string& etiqueta,
                                       int nivel,
                                       const std::string& contexto) {
    Ambito ambito;
    ambito.id = siguienteIdAmbito++;
    ambito.etiqueta = etiqueta;
    ambito.nivel = nivel;
    ambito.contexto = contexto;
    pilaAmbitos.push_back(std::move(ambito));
    contextoActual = contexto;
}

void AnalizadorSemantico::salirAmbito() {
    if (!pilaAmbitos.empty()) {
        pilaAmbitos.pop_back();
    }
    if (!pilaAmbitos.empty()) {
        contextoActual = pilaAmbitos.back().contexto;
    }
}

bool AnalizadorSemantico::declarar(const std::string& nombre,
                                   const TipoSem& tipo,
                                   const std::string& categoria, int linea,
                                   int columna) {
    Ambito& actual = pilaAmbitos.back();
    const auto encontrado = actual.indices.find(nombre);
    if (encontrado != actual.indices.end()) {
        const Simbolo& anterior = simbolos[encontrado->second];
        reportar("SEM03", linea, columna,
                 "el identificador '" + nombre +
                     "' ya fue declarado en el mismo ámbito (" +
                     anterior.categoria + ")",
                 "Declaración anterior en la línea " +
                     std::to_string(anterior.linea) + ".");
        return false;
    }

    Simbolo simbolo;
    simbolo.nombre = nombre;
    simbolo.tipo = tipo;
    simbolo.ancho = tipo.ancho();
    simbolo.offset = offsetActual;
    simbolo.contexto = contextoActual;
    simbolo.categoria = categoria;
    simbolo.ambito = actual.etiqueta;
    simbolo.nivel = actual.nivel;
    simbolo.linea = linea;
    simbolo.columna = columna;
    simbolos.push_back(simbolo);
    actual.indices[nombre] = simbolos.size() - 1;
    offsetActual += simbolo.ancho;
    return true;
}

const Simbolo* AnalizadorSemantico::buscarVariable(
    const std::string& nombre) const {
    for (auto ambito = pilaAmbitos.rbegin(); ambito != pilaAmbitos.rend();
         ++ambito) {
        const auto encontrado = ambito->indices.find(nombre);
        if (encontrado != ambito->indices.end()) {
            const Simbolo& simbolo = simbolos[encontrado->second];
            if (simbolo.categoria != "funcion") {
                return &simbolo;
            }
            return nullptr;
        }
    }
    return nullptr;
}

const FuncionFirma* AnalizadorSemantico::buscarFuncion(
    const std::string& nombre) const {
    const auto encontrado = indiceFunciones.find(nombre);
    if (encontrado == indiceFunciones.end()) {
        return nullptr;
    }
    return &funciones[encontrado->second];
}

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

TipoSem AnalizadorSemantico::tipoDesdeCadena(const std::string& texto,
                                             int linea, int columna,
                                             bool permitirVoid) {
    TipoSem tipo;
    std::string base;
    std::size_t i = 0;
    while (i < texto.size() && texto[i] != '[') {
        if (!std::isspace(static_cast<unsigned char>(texto[i]))) {
            base += texto[i];
        }
        ++i;
    }

    if (base == "int") {
        tipo.base = TipoSem::Base::INT;
    } else if (base == "float") {
        tipo.base = TipoSem::Base::FLOAT;
    } else if (base == "char") {
        tipo.base = TipoSem::Base::CHAR;
    } else if (base == "boolean") {
        tipo.base = TipoSem::Base::BOOLEAN;
    } else if (base == "void" && permitirVoid) {
        tipo.base = TipoSem::Base::VOID;
    } else if (base.empty()) {
        reportar("SEM13", linea, columna, "falta el tipo de dato");
        return tipo;
    } else {
        reportar("SEM13", linea, columna,
                 "el tipo base '" + base + "' no es válido");
        return tipo;
    }

    while (i < texto.size()) {
        if (texto[i] != '[') {
            reportar("SEM13", linea, columna,
                     "la declaración del tipo '" + texto +
                         "' tiene un formato inválido");
            return tipo;
        }
        ++i;
        const std::size_t inicio = i;
        long long valor = 0;
        while (i < texto.size() &&
               std::isdigit(static_cast<unsigned char>(texto[i]))) {
            valor = valor * 10 + (texto[i] - '0');
            if (valor > 1000000LL) {
                reportar("SEM13", linea, columna,
                         "la dimensión del arreglo es demasiado grande");
                return tipo;
            }
            ++i;
        }
        if (inicio == i) {
            reportar("SEM13", linea, columna,
                     "la dimensión del arreglo no tiene un tamaño entero");
            return tipo;
        }
        if (i >= texto.size() || texto[i] != ']') {
            reportar("SEM13", linea, columna,
                     "falta ']' en la dimensión del arreglo");
            return tipo;
        }
        ++i;
        if (valor <= 0) {
            reportar("SEM13", linea, columna,
                     "la dimensión del arreglo debe ser mayor que cero");
            return tipo;
        }
        tipo.dimensiones.push_back(static_cast<int>(valor));
    }

    if (tipo.esVoid() && !tipo.dimensiones.empty()) {
        reportar("SEM13", linea, columna,
                 "void no puede tener dimensiones de arreglo");
    }
    if (!tipo.esVoid() && tipo.ancho() == 0) {
        reportar("SEM13", linea, columna,
                 "el tipo '" + tipo.nombre() + "' ocupa demasiado espacio");
    }
    return tipo;
}

bool AnalizadorSemantico::esAsignable(const TipoSem& destino,
                                      const TipoSem& origen) const {
    if (destino.esDesconocido() || origen.esDesconocido()) {
        return true;
    }
    if (origen.esVoid()) {
        return true;  // el error de void se reporta al usar la funcion
    }

    if (destino.esArreglo() || origen.esArreglo()) {
        return destino.base == origen.base &&
               destino.dimensiones == origen.dimensiones;
    }

    if (destino.base == origen.base) {
        return true;
    }
    // Conversion implicita permitida: int -> float.
    if (destino.base == TipoSem::Base::FLOAT &&
        origen.base == TipoSem::Base::INT) {
        return true;
    }
    return false;
}

bool AnalizadorSemantico::sonComparables(const TipoSem& izquierda,
                                         const TipoSem& derecha) const {
    if (izquierda.esDesconocido() || derecha.esDesconocido()) {
        return true;
    }
    if (izquierda.esNumerico() && derecha.esNumerico()) {
        return true;
    }
    return !izquierda.esArreglo() && !derecha.esArreglo() &&
           izquierda.base == derecha.base;
}

std::string AnalizadorSemantico::firmaDe(
    const FuncionFirma& funcion) const {
    std::string firma = funcion.nombre + "(";
    for (std::size_t i = 0; i < funcion.parametros.size(); ++i) {
        if (i > 0) {
            firma += ", ";
        }
        firma += funcion.parametros[i].tipo.nombre() + " " +
                 funcion.parametros[i].nombre;
    }
    firma += ") -> " + funcion.retorno.nombre();
    return firma;
}

void AnalizadorSemantico::reportar(const std::string& codigo, int linea,
                                   int columna, const std::string& mensaje,
                                   const std::string& pista) {
    ErrorSemantico error;
    error.codigo = codigo;
    error.linea = linea > 0 ? linea : 1;
    error.columna = columna > 0 ? columna : 1;
    error.mensaje = mensaje;
    error.pista = pista;
    errores.push_back(std::move(error));
}

// ---------------------------------------------------------------------------
// Reporte de la tabla de simbolos
// ---------------------------------------------------------------------------

void AnalizadorSemantico::imprimirTabla(std::ostream& salida) const {
    salida << "TABLA DE SÍMBOLOS\n";
    salida << std::string(112, '-') << "\n";
    salida << std::left << std::setw(4) << "#" << std::setw(16) << "NOMBRE"
           << std::setw(18) << "TIPO" << std::setw(7) << "ANCHO"
           << std::setw(8) << "OFFSET" << std::setw(12) << "CONTEXTO"
           << std::setw(11) << "CATEGORIA" << std::setw(24) << "AMBITO"
           << std::setw(6) << "NIVEL" << "LINEA\n";
    salida << std::string(112, '-') << "\n";

    for (std::size_t i = 0; i < simbolos.size(); ++i) {
        const Simbolo& simbolo = simbolos[i];
        salida << std::left << std::setw(4) << (i + 1) << std::setw(16)
               << recortar(simbolo.nombre, 15) << std::setw(18)
               << recortar(simbolo.tipo.nombre(), 17) << std::setw(7)
               << simbolo.ancho << std::setw(8) << simbolo.offset
               << std::setw(12) << recortar(simbolo.contexto, 11)
               << std::setw(11) << recortar(simbolo.categoria, 10)
               << std::setw(24) << recortar(simbolo.ambito, 23)
               << std::setw(6) << simbolo.nivel << simbolo.linea << "\n";
    }

    salida << std::string(112, '-') << "\n";
    salida << "Total: " << simbolos.size() << " símbolo(s) registrado(s).\n";
}

void AnalizadorSemantico::imprimirFirmas(std::ostream& salida) const {
    salida << "FIRMAS DE FUNCIONES\n";
    salida << std::string(72, '-') << "\n";
    for (const FuncionFirma& funcion : funciones) {
        salida << firmaDe(funcion) << "\n";
    }
    salida << std::string(72, '-') << "\n";
}
