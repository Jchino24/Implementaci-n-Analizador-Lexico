#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "Consola.h"
#include "Parser.h"
#include "Semantico.h"
#include "Token.h"

namespace {

void imprimirUso(const std::string& programa) {
    std::cout << "Uso: " << programa << " <archivo.lp>\n\n"
              << "Ejemplo:\n"
              << "  " << programa << " casos_de_prueba/valido_basico.lp\n";
}

std::string recortar(const std::string& texto, std::size_t maximo) {
    if (texto.size() <= maximo) {
        return texto;
    }
    return texto.substr(0, maximo - 3) + "...";
}

std::string expandirTabs(const std::string& linea) {
    std::string resultado;
    for (const char c : linea) {
        if (c == '\t') {
            resultado += "    ";
        } else {
            resultado += c;
        }
    }
    return resultado;
}

int columnaVisual(const std::string& linea, int columna) {
    int visual = 0;
    for (int i = 0; i < columna - 1 && i < static_cast<int>(linea.size()); ++i) {
        visual += linea[static_cast<std::size_t>(i)] == '\t' ? 4 : 1;
    }
    return visual;
}

void imprimirFragmento(const std::vector<std::string>& lineas, int linea,
                       int columna) {
    if (linea < 1 || linea > static_cast<int>(lineas.size())) {
        return;
    }
    const std::string& original =
        lineas[static_cast<std::size_t>(linea - 1)];
    std::cout << "   " << std::right << std::setw(4) << linea << " | "
              << expandirTabs(original) << "\n";
    std::cout << "        | "
              << std::string(columnaVisual(original, columna), ' ') << "^\n";
}

void imprimirError(const ErrorCompilacion& error,
                   const std::vector<std::string>& lineas) {
    const std::string etiqueta =
        error.tipo == TipoError::LEXICO ? "[ERROR LEXICO]" : "[ERROR SINTACTICO]";

    std::cout << etiqueta << " Línea " << error.linea << ": "
              << error.mensaje << "\n";

    imprimirFragmento(lineas, error.linea, error.columna);

    if (!error.pista.empty()) {
        std::cout << "        Sugerencia: " << error.pista << "\n";
    }
    std::cout << "\n";
}

void imprimirErrorSemantico(const ErrorSemantico& error,
                            const std::vector<std::string>& lineas) {
    std::cout << "[ERROR SEMÁNTICO " << error.codigo << "] Línea "
              << error.linea << ", columna " << error.columna << ": "
              << error.mensaje << "\n";

    imprimirFragmento(lineas, error.linea, error.columna);

    if (!error.pista.empty()) {
        std::cout << "        Sugerencia: " << error.pista << "\n";
    }
    std::cout << "\n";
}

void imprimirTokens(const std::vector<Token>& tokens) {
    std::cout << "SECUENCIA DE TOKENS\n";
    std::cout << std::string(60, '-') << "\n";
    std::cout << std::left << std::setw(5) << "#" << std::setw(24) << "LEXEMA"
              << std::setw(16) << "TOKEN" << "LINEA\n";
    std::cout << std::string(60, '-') << "\n";

    std::size_t numero = 0;
    for (const Token& token : tokens) {
        if (token.tipo == FIN_ARCHIVO) {
            continue;
        }
        ++numero;
        std::string lexema = token.lexema.empty() ? "<vacio>" : token.lexema;
        std::cout << std::left << std::setw(5) << numero << std::setw(24)
                  << recortar(lexema, 22) << std::setw(16)
                  << tokenTypeToString(token.tipo) << token.linea << "\n";
    }
    std::cout << std::string(60, '-') << "\n";
    std::cout << "Total: " << numero << " tokens\n\n";
}

std::string archivoPorDefecto() {
    const std::vector<std::string> candidatos = {
        "casos_de_prueba/valido_basico.lp",
        "../casos_de_prueba/valido_basico.lp"};
    for (const std::string& candidato : candidatos) {
        std::ifstream archivo(candidato);
        if (archivo.good()) {
            return candidato;
        }
    }
    return "";
}

void imprimirEncabezado(const std::string& ruta) {
    std::cout << std::string(60, '=') << "\n";
    std::cout << " ANALIZADOR LÉXICO, SINTÁCTICO Y SEMÁNTICO - LENGUAJE LP\n";
    std::cout << " Entregable 3: integración de fases y tabla de símbolos\n";
    std::cout << std::string(60, '=') << "\n";
    std::cout << "Archivo: " << ruta << "\n\n";
}

}  // namespace

int main(int argc, char* argv[]) {
    configurarConsolaUtf8();

    std::string ruta;

    for (int i = 1; i < argc; ++i) {
        const std::string argumento = argv[i];
        if (argumento == "-h" || argumento == "--ayuda") {
            imprimirUso(argv[0]);
            return 0;
        }
        if (!argumento.empty() && argumento[0] == '-') {
            std::cerr << "Opción desconocida: " << argumento << "\n\n";
            imprimirUso(argv[0]);
            return 2;
        }
        if (!ruta.empty()) {
            std::cerr << "Error: solo se puede analizar un archivo .lp.\n\n";
            imprimirUso(argv[0]);
            return 2;
        }
        ruta = argumento;
    }

    if (ruta.empty()) {
        ruta = archivoPorDefecto();
    }
    if (ruta.empty()) {
        std::cerr << "Error: no se indicó un archivo .lp.\n\n";
        imprimirUso(argv[0]);
        return 2;
    }

    Parser parser(ruta);
    if (!parser.archivoAbierto()) {
        std::cerr << "Error: no se pudo abrir el archivo: " << ruta << "\n";
        return 2;
    }

    imprimirEncabezado(ruta);

    const bool exitoSintactico = parser.analizar();

    imprimirTokens(parser.obtenerTokens());

    std::cout << "DIAGNÓSTICO LÉXICO Y SINTÁCTICO\n";
    std::cout << std::string(60, '-') << "\n";
    if (parser.obtenerErrores().empty()) {
        std::cout << "Sin errores léxicos ni sintácticos.\n\n";
    } else {
        for (const ErrorCompilacion& error : parser.obtenerErrores()) {
            imprimirError(error, parser.obtenerLineas());
        }
    }

    bool exitoSemantico = false;

    if (exitoSintactico) {
        std::cout << "ÁRBOL DE SINTAXIS ABSTRACTA (AST)\n";
        std::cout << std::string(60, '-') << "\n";
        imprimirAst(parser.obtenerAst(), std::cout);
        std::cout << "\n";

        std::cout << std::string(60, '=') << "\n";
        std::cout << "=== ANÁLISIS SEMÁNTICO ===\n";
        std::cout << std::string(60, '=') << "\n\n";

        AnalizadorSemantico semantico(parser.obtenerAst());
        exitoSemantico = semantico.analizar();

        semantico.imprimirTabla(std::cout);
        std::cout << "\n";
        semantico.imprimirFirmas(std::cout);
        std::cout << "\n";

        std::cout << "DIAGNÓSTICO SEMÁNTICO\n";
        std::cout << std::string(60, '-') << "\n";
        if (semantico.obtenerErrores().empty()) {
            std::cout << "Sin errores semánticos.\n\n";
        } else {
            for (const ErrorSemantico& error : semantico.obtenerErrores()) {
                imprimirErrorSemantico(error, parser.obtenerLineas());
            }
        }
    } else {
        std::cout << "El análisis semántico no se ejecuta porque el programa "
                     "contiene errores léxicos o sintácticos.\n\n";
    }

    std::cout << std::string(60, '=') << "\n";
    if (exitoSintactico && exitoSemantico) {
        std::cout << "RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE VÁLIDO\n";
        return 0;
    }
    if (exitoSintactico) {
        std::cout << "RESULTADO FINAL: PROGRAMA SEMÁNTICAMENTE INVÁLIDO\n";
        return 1;
    }

    std::cout << "RESULTADO FINAL: PROGRAMA CON ERRORES\n";
    return 1;
}
