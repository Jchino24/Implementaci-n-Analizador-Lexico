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
    func mostrar(x)
    if (x > 0) {
        y = y + 1;
    }
}
