public class Strings {
    public static void main(String[] args) {
        String s = "Software";
        String t = s + " Basico " + 2026 + ' ' + 1.5 + " " + true + " " + 10L + " " + 2.5f + " " + null;
        System.out.println(t); System.out.println(t.length());
        System.out.println(s.charAt(0)); System.out.println(s.substring(4)); System.out.println(s.substring(1, 4));
        System.out.println(s.indexOf('w')); System.out.println(s.indexOf("are")); System.out.println(s.toUpperCase());
        System.out.println(s.toLowerCase()); System.out.println(s.equals("Software")); System.out.println(s == "Software");
        System.out.println(s.compareTo("Soft")); System.out.println("abc".compareTo("abd")); System.out.println("  oi  ".trim() + "|");
        System.out.println(s.hashCode()); System.out.println(s.contains("ware")); System.out.println(s.startsWith("Soft"));
        System.out.println(s.replace('o', '0')); System.out.println(s.isEmpty());
        StringBuilder sb = new StringBuilder();
        for (int i = 0; i < 5; i++) sb.append(i).append(',');
        sb.setLength(sb.length() - 1); System.out.println(sb.toString()); System.out.println(sb.reverse());
        String r = ""; for (char c = 'a'; c <= 'e'; c++) r += c; System.out.println(r);
        char[] cs = s.toCharArray(); int vogais = 0; for (char c : cs) if ("aeiou".indexOf(c) >= 0) vogais++; System.out.println(vogais);
        System.out.println(String.valueOf(42) + String.valueOf(3.0) + String.valueOf('x'));
        System.out.println(Integer.parseInt("-123") + 1); System.out.println(Integer.toString(255) + Integer.valueOf(5));
        Integer boxed = 127; int un = boxed; System.out.println(boxed + un); System.out.println(boxed.equals(127));
        Double dd = 2.5; System.out.println(dd * 2); Long ll = 5L; System.out.println(ll + 1);
        Character ch = 'z'; System.out.println(ch); System.out.println(Character.isDigit('5') + " " + Character.toUpperCase('q'));
        switch (s) { case "Software": System.out.println("switch string ok"); break; default: System.out.println("errado"); }
        String acento = "ação é ótimo"; System.out.println(acento + " " + acento.length());
        try { Integer.parseInt("12a"); } catch (NumberFormatException e) { System.out.println(e.getMessage()); }
        try { s.charAt(50); } catch (StringIndexOutOfBoundsException e) { System.out.println("fora da string"); }
        Object o = new StringBuilder("sb"); System.out.println(o); System.out.println("x".equals(null));
    }
}
