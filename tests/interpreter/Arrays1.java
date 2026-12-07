public class Arrays1 {
    static int soma(int[] v) { int s = 0; for (int x : v) s += x; return s; }
    public static void main(String[] args) {
        int[] v = new int[5];
        for (int i = 0; i < v.length; i++) v[i] = i * i;
        System.out.println(soma(v)); System.out.println(v.length);
        int[] w = {3, 1, 4, 1, 5, 9, 2, 6};
        for (int i = 0; i < w.length; i++)
            for (int j = 0; j < w.length - 1 - i; j++)
                if (w[j] > w[j + 1]) { int t = w[j]; w[j] = w[j + 1]; w[j + 1] = t; }
        for (int x : w) System.out.print(x + " ");
        System.out.println();
        long[] l = {1L << 40, -5L}; System.out.println(l[0] + l[1]);
        double[] d = new double[3]; d[1] = 2.5; System.out.println(d[0] + d[1]);
        float[] f = {1.5f, 2.25f}; System.out.println(f[0] * f[1]);
        char[] c = {'o', 'l', 'a'}; System.out.println(c); System.out.println(new String(c) + "!");
        byte[] b = {(byte) 200, 100}; System.out.println(b[0] + b[1]);
        short[] s = {-30000, 30000}; System.out.println(s[0] - s[1]);
        boolean[] z = new boolean[2]; z[1] = true; System.out.println(z[0] + " " + z[1]);
        int[][] m = new int[3][4];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) m[i][j] = i * 10 + j;
        System.out.println(m[2][3]); System.out.println(m.length + " " + m[0].length);
        int[][] tri = new int[4][];
        for (int i = 0; i < 4; i++) { tri[i] = new int[i + 1]; tri[i][0] = tri[i][i] = 1;
            for (int j = 1; j < i; j++) tri[i][j] = tri[i - 1][j - 1] + tri[i - 1][j]; }
        for (int[] row : tri) { for (int x : row) System.out.print(x + " "); System.out.println(); }
        String[] nomes = {"ana", "bia", "caio"}; System.out.println(nomes[2] + nomes.length);
        String[][][] cubo = new String[2][2][2]; cubo[1][1][1] = "fundo"; System.out.println(cubo[1][1][1] + cubo[0][0][0]);
        int[] copia = w.clone(); copia[0] = 99; System.out.println(w[0] + " " + copia[0]);
        int[] dest = new int[4]; System.arraycopy(w, 2, dest, 1, 3); System.out.println(dest[0] + "," + dest[1] + "," + dest[3]);
        Object o = v; System.out.println(o instanceof int[]); System.out.println(o instanceof Object);
        Object[] objs = nomes; System.out.println(objs instanceof String[]);
        try { v[5] = 1; } catch (ArrayIndexOutOfBoundsException e) { System.out.println("pegou: " + e.getMessage()); }
        try { int[] neg = new int[-1]; } catch (NegativeArraySizeException e) { System.out.println("negativo: " + e.getMessage()); }
    }
}
