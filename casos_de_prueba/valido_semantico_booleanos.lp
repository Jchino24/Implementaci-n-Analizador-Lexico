main() {
    boolean a;
    boolean b;
    int x;
    x = 5;
    a = x > 0;
    b = !a || (x == 5);
    if (a && b) {
        println("ok");
    }
    while (!b) {
        b = a;
    }
}
