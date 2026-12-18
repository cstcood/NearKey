package local.nearkey.pc;
import java.io.*;
import java.security.*;
import java.security.interfaces.ECPublicKey;
import java.util.Arrays;
public final class Wire {
 static byte[] fixed(byte[] b)throws IOException{
  if(b.length<1||b.length>33||(b.length==33&&b[0]!=0))throw new IOException();
  byte[] v=new byte[32];int n=Math.min(32,b.length);System.arraycopy(b,b.length-n,v,32-n,n);return v;
 }
 static byte[] publicXY(PublicKey pub)throws Exception{
  java.security.spec.ECPoint p=((ECPublicKey)pub).getW();ByteArrayOutputStream b=new ByteArrayOutputStream();
  b.write(fixed(p.getAffineX().toByteArray()));b.write(fixed(p.getAffineY().toByteArray()));return b.toByteArray();
 }
 static byte[] answer(byte[] request,PrivateKey secret,PublicKey pub)throws Exception{
  if(request.length!=36||request[0]!='N'||request[1]!='K'||request[2]!='0'||request[3]!='1')throw new IOException();
  Signature s=Signature.getInstance("SHA256withECDSA");s.initSign(secret);s.update(request);
  DataInputStream d=new DataInputStream(new ByteArrayInputStream(s.sign()));
  if(d.readUnsignedByte()!=48||d.readUnsignedByte()!=d.available())throw new IOException();
  ByteArrayOutputStream out=new ByteArrayOutputStream();out.write(1);out.write(publicXY(pub));
  for(int i=0;i<2;i++){
   if(d.readUnsignedByte()!=2)throw new IOException();
   byte[] n=new byte[d.readUnsignedByte()];d.readFully(n);out.write(fixed(n));
  }
  if(d.available()!=0)throw new IOException();return out.toByteArray();
 }
}
