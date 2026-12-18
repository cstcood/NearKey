package local.nearkey.pc;
import java.io.*;
import java.security.*;
public class Check{
 public static void main(String[] args)throws Exception{
  KeyPairGenerator g=KeyPairGenerator.getInstance("EC");g.initialize(new java.security.spec.ECGenParameterSpec("secp256r1"));
  KeyPair pair=g.generateKeyPair();byte[] c=new byte[36];
  for(int i=0;i<300;i++){
   new SecureRandom().nextBytes(c);c[0]='N';c[1]='K';c[2]='0';c[3]='1';
   byte[] a=Wire.answer(c,pair.getPrivate(),pair.getPublic());
   if(a.length!=129||a[0]!=1)throw new Exception();
   if(i==299)try(FileOutputStream f=new FileOutputStream("bin/signature.bin")){f.write(a,1,64);f.write(c);f.write(a,65,64);}
  }
  System.out.println("300 ECDSA signatures encoded");
 }
}
