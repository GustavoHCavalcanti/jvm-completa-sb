public class Aritmetica {
    static int soma(int a, int b) { return a + b; }
    public static void main(String[] args) {
        int a = 17, b = 5;
        System.out.println(a + b); System.out.println(a - b); System.out.println(a * b);
        System.out.println(a / b); System.out.println(a % b); System.out.println(-a / b); System.out.println(-a % b);
        System.out.println(a << 3); System.out.println(-a >> 2); System.out.println(-a >>> 28);
        System.out.println(a & b); System.out.println(a | b); System.out.println(a ^ b); System.out.println(~a);
        System.out.println(Integer.MAX_VALUE + 1); System.out.println(Integer.MIN_VALUE / -1);
        long x = 123456789012L, y = -98765L;
        System.out.println(x + y); System.out.println(x * y); System.out.println(x / y); System.out.println(x % y);
        System.out.println(x << 5); System.out.println(y >> 3); System.out.println(y >>> 40);
        System.out.println(Long.MAX_VALUE); System.out.println(Long.MIN_VALUE);
        float f = 3.5f, g = -1.25f;
        System.out.println(f + g); System.out.println(f * g); System.out.println(f / g); System.out.println(f % g);
        System.out.println(1.0f / 3); System.out.println(0.1f + 0.2f);
        double d = 10.0, e = 3.0;
        System.out.println(d / e); System.out.println(d % e); System.out.println(0.1 + 0.2);
        System.out.println(1e10); System.out.println(1.0E-5); System.out.println(123456.789); System.out.println(1e7);
        System.out.println(100.0); System.out.println(-0.0); System.out.println(0.001);
        System.out.println(1.0 / 0); System.out.println(-1.0 / 0); System.out.println(0.0 / 0);
        System.out.println((int) 3.99); System.out.println((int) -3.99); System.out.println((long) 1e19);
        System.out.println((int) Double.NaN); System.out.println((char) 65); System.out.println((byte) 200);
        System.out.println((short) 70000); System.out.println((float) 1.1); System.out.println((double) 1.1f);
        System.out.println((int) 123456789012L); System.out.println((float) 123456789012L);
        int i = 0; i++; i += 10; i -= 3; i *= 2; i /= 3; System.out.println(i);
        System.out.println(soma(2, 3));
        char c = 'a'; c++; System.out.println(c); System.out.println(c + 1); System.out.println((char) (c + 1));
        boolean t = a > b && b > 0; System.out.println(t); System.out.println(!t);
        System.out.println(5 > 3 ? "maior" : "menor");
        System.out.println(Math.max(3, 9) + Math.abs(-4) + Math.min(-2, 7));
        System.out.println(Math.sqrt(2.0)); System.out.println(Math.pow(2, 10));
        System.out.println(Double.MAX_VALUE); System.out.println(Float.MIN_VALUE);
        System.out.println(3.0f); System.out.println(1.0E20f); System.out.println(12345678.0f);
    }
}
