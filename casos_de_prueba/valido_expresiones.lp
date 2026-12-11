main() {
    int a;
    int b;
    int c;
    int r;
    boolean logico;
    a = 2;
    b = 3;
    c = 4;
    r = a + b * c - 5 / 2 % 3;
    r = (a + b) * (c - 1);
    logico = !(a < b) && (a != c) || (b <= c);
    r = -a + b;
    logico = (a == b) || (a != c && !(c < 0));
    r = +a;
    if (logico) {
        r = r + 1;
    }
}
