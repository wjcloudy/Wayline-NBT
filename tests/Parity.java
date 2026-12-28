package dev.wayline;
import java.nio.file.*;
class Guide { static final double KM=1.609344; }
class Parity {
    public static void main(String[] args)throws Exception {
        int n=0;
        for(String row:Files.readAllLines(Paths.get("build/parity.tsv"))){
            String[] s=row.split(" ");
            double[] d=new double[6];
            for(int i=0;i<6;++i)d[i]=Double.parseDouble(s[i]);
            Energy e=new Energy(37.9,d[1],d[0],12);e.health(90);
            if(Math.abs(e.range()-d[3])>1e-8 || Math.abs(e.arrival(d[2])-d[4])>1e-8 || Math.abs(e.safeMiles()-d[5])>1e-8)
                throw new AssertionError(row);
            n++;
        }
        if(n!=300)throw new AssertionError(n);
        System.out.println("PASS "+n+" comparisons against Android Energy.java");
    }
}
