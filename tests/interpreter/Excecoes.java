class SaldoInsuficiente extends Exception { int falta; SaldoInsuficiente(String msg, int falta) { super(msg); this.falta = falta; } }
class Conta { int saldo; void saca(int v) throws SaldoInsuficiente { if (v > saldo) throw new SaldoInsuficiente("saldo baixo", v - saldo); saldo -= v; } }
public class Excecoes {
    static int divide(int a, int b) { return a / b; }
    static int comFinally() { try { return 1; } finally { System.out.println("finally rodou"); } }
    static void nivel3() { throw new IllegalStateException("do nivel 3"); }
    static void nivel2() { nivel3(); }
    public static void main(String[] args) {
        try { divide(1, 0); } catch (ArithmeticException e) { System.out.println("pegou " + e.getMessage()); }
        Conta c = new Conta(); c.saldo = 50;
        try { c.saca(30); c.saca(30); } catch (SaldoInsuficiente e) { System.out.println(e.getMessage() + " falta " + e.falta); }
        System.out.println(comFinally());
        try { nivel2(); } catch (RuntimeException e) { System.out.println(e); }
        try { Object o = null; o.toString(); } catch (NullPointerException e) { System.out.println("NPE"); }
        try { throw new Exception("generica"); } catch (Exception e) { System.out.println(e.getMessage()); } finally { System.out.println("fim"); }
        try { try { throw new RuntimeException("dentro"); } finally { System.out.println("finally interno"); } } catch (RuntimeException e) { System.out.println("fora " + e.getMessage()); }
        try { long z = 0; System.out.println(5L / z); } catch (ArithmeticException e) { System.out.println("long / 0"); }
        try { recursao(0); } catch (StackOverflowError e) { System.out.println("estouro da pilha"); }
        int[] v = new int[2];
        v[3] = 1;
    }
    static int recursao(int n) { return recursao(n + 1) + 1; }
}
