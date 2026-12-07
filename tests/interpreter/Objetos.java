interface Forma { double area(); default String nome() { return "forma"; } }
abstract class Animal {
    protected String nome; protected int idade; static int criados = 0;
    Animal(String nome, int idade) { this.nome = nome; this.idade = idade; criados++; }
    abstract String som();
    String descreve() { return nome + " (" + idade + ") faz " + som(); }
}
class Gato extends Animal { int vidas = 7; Gato(String n) { super(n, 3); } String som() { return "miau"; }
    @Override public String toString() { return "Gato " + nome + " vidas=" + vidas; } }
class Cachorro extends Animal { Cachorro(String n, int i) { super(n, i); } String som() { return "au"; }
    String descreve() { return "Cachorro: " + super.descreve(); } }
class Circulo implements Forma { double r; Circulo(double r) { this.r = r; } public double area() { return 3.0 * r * r; } public String nome() { return "circulo"; } }
class Quadrado implements Forma { double l; Quadrado(double l) { this.l = l; } public double area() { return l * l; } }
class Ponto { int x, y; long id; Ponto(int x, int y) { this.x = x; this.y = y; id = 1000000000000L + x; }
    Ponto soma(Ponto o) { return new Ponto(x + o.x, y + o.y); }
    public boolean equals(Object o) { if (!(o instanceof Ponto)) return false; Ponto p = (Ponto) o; return x == p.x && y == p.y; }
    public int hashCode() { return 31 * x + y; } }
class Contador { private static int total; static { total = 100; } static int proximo() { return ++total; } }
public class Objetos {
    public static void main(String[] args) {
        Animal[] bichos = { new Gato("Tom"), new Cachorro("Rex", 5) };
        for (Animal a : bichos) System.out.println(a.descreve());
        System.out.println(Animal.criados);
        System.out.println(bichos[0]);
        Forma[] formas = { new Circulo(2), new Quadrado(3) };
        double total = 0; for (Forma f : formas) { total += f.area(); System.out.println(f.nome() + " " + f.area()); }
        System.out.println(total);
        Ponto p = new Ponto(1, 2).soma(new Ponto(3, 4)); System.out.println(p.x + "," + p.y + " id=" + p.id);
        System.out.println(p.equals(new Ponto(4, 6))); System.out.println(p.hashCode());
        System.out.println(Contador.proximo()); System.out.println(Contador.proximo());
        Object o = bichos[1];
        System.out.println(o instanceof Animal); System.out.println(o instanceof Gato); System.out.println(o instanceof Cachorro);
        try { Gato g = (Gato) o; } catch (ClassCastException e) { System.out.println("cast falhou"); }
        Gato g = (Gato) bichos[0]; g.vidas--; System.out.println(g.vidas);
        Object nada = null; System.out.println(nada instanceof Object);
        System.out.println(formas[1] instanceof Forma);
    }
}
