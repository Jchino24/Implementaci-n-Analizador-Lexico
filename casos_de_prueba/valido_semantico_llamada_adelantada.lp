int primera() {
    int x;
    x = func segunda();
    return x;
}

int segunda() {
    return 7;
}

main() {
    int x;
    x = func primera();
    println(x);
}
