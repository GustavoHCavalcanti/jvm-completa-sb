enum Cor { VERMELHO, VERDE, AZUL; Cor proxima() { return values()[(ordinal() + 1) % values().length]; } }
public class Enums {
    static final int CONST = 42; static final String NOME = "jvm"; static int[] tabela = new int[3];
    static { for (int i = 0; i < tabela.length; i++) tabela[i] = i * 100; }
    public static void main(String[] args) {
        for (Cor c : Cor.values()) System.out.println(c + " " + c.ordinal() + " -> " + c.proxima());
        Cor c = Cor.values()[1];
        switch (c) { case VERDE: System.out.println("e verde"); break; default: System.out.println("nao"); }
        System.out.println(c == Cor.VERDE); System.out.println(c.name().length());
        System.out.println(CONST + NOME + tabela[2]);
        System.out.println(args.length);
    }
}
