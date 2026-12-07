public class Matriz {
    static double[][] multiplica(double[][] a, double[][] b) {
        int n = a.length, m = b[0].length, k = b.length; double[][] c = new double[n][m];
        for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) { double s = 0; for (int x = 0; x < k; x++) s += a[i][x] * b[x][j]; c[i][j] = s; }
        return c;
    }
    public static void main(String[] args) {
        double[][] a = {{1, 2}, {3, 4}}, b = {{0.5, -1}, {2, 0.25}};
        double[][] c = multiplica(a, b);
        for (double[] linha : c) { for (double v : linha) System.out.print(v + " "); System.out.println(); }
        long[][] l = new long[2][2]; l[1][1] = Long.MAX_VALUE; System.out.println(l[1][1] - 1);
        char[][] tab = new char[3][3];
        for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) tab[i][j] = (i + j) % 2 == 0 ? 'X' : 'O';
        for (char[] r : tab) System.out.println(new String(r));
    }
}
