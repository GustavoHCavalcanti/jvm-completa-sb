public class Controle {
    static int fat(int n) { return n <= 1 ? 1 : n * fat(n - 1); }
    static long fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
    static int mdc(int a, int b) { return b == 0 ? a : mdc(b, a % b); }
    static void hanoi(int n, char de, char para, char via, int[] cont) { if (n == 0) return; hanoi(n - 1, de, via, para, cont); cont[0]++; hanoi(n - 1, via, para, de, cont); }
    static String dia(int d) { switch (d) { case 1: return "dom"; case 2: return "seg"; case 3: return "ter"; case 7: return "sab"; default: return "?"; } }
    static int esparso(int x) { switch (x) { case -100: return 1; case 0: return 2; case 1000: return 3; case 99999: return 4; default: return 0; } }
    public static void main(String[] args) {
        System.out.println(fat(10)); System.out.println(fib(25)); System.out.println(mdc(1071, 462));
        int[] c = {0}; hanoi(10, 'A', 'C', 'B', c); System.out.println(c[0]);
        for (int i = 1; i <= 8; i++) System.out.print(dia(i) + " "); System.out.println();
        System.out.println(esparso(-100) + esparso(0) + esparso(1000) + esparso(99999) + esparso(5));
        int soma = 0, i = 0; while (true) { i++; if (i % 2 == 0) continue; if (i > 15) break; soma += i; } System.out.println(soma);
        int k = 10; do { k -= 3; } while (k > 0); System.out.println(k);
        outer: for (int a = 0; a < 5; a++) for (int b = 0; b < 5; b++) { if (a * b == 6) { System.out.println(a + "x" + b); break outer; } }
        long acc = 0; for (int n = 0; n < 1000000; n++) acc += n % 7; System.out.println(acc);
        int primos = 0; for (int n = 2; n < 5000; n++) { boolean p = true; for (int d = 2; d * d <= n; d++) if (n % d == 0) { p = false; break; } if (p) primos++; } System.out.println(primos);
    }
}
