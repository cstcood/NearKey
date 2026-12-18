package local.nearkey.pc;

import android.app.*;
import android.bluetooth.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import java.io.*;
import java.security.*;
import java.util.UUID;
import java.util.concurrent.*;

public final class Link extends Service {
 static final String STOP="local.nearkey.pc.STOP";
 static final UUID ID=UUID.fromString("e49eb832-570a-4399-8e27-d1733701b742");
 static volatile String state="未开启";
 static volatile boolean listening;
 private volatile boolean running;
 private volatile BluetoothSocket session;
 private final java.util.Set<BluetoothSocket> peers=ConcurrentHashMap.newKeySet();
 private final ExecutorService clients=Executors.newFixedThreadPool(2);
 private volatile BluetoothServerSocket server;
 private final Object signal=new Object();
 private final ScheduledExecutorService timer=Executors.newSingleThreadScheduledExecutor();
 private BluetoothAdapter adapter;
 private SharedPreferences prefs;
 private NotificationManager notifications;
 private Thread worker;
 private boolean registered;
 private final Handler main=new Handler(Looper.getMainLooper());

 static boolean allowed(Context c){
  return Build.VERSION.SDK_INT<31||c.checkSelfPermission("android.permission.BLUETOOTH_CONNECT")==PackageManager.PERMISSION_GRANTED;
 }
 static boolean wants(Context c){
  SharedPreferences p=c.getSharedPreferences(Main.PREFS,0);
  return p.getBoolean("enabled",false)&&BluetoothAdapter.checkBluetoothAddress(p.getString("pc",""));
 }
 static void start(Context c){
  if(!allowed(c)||!wants(c))return;
  try{c.startForegroundService(new Intent(c,Link.class));}
  catch(RuntimeException ex){state="系统限制了后台启动，请检查自启动和省电设置";}
 }
 static void stop(Context c){
  c.getSharedPreferences(Main.PREFS,0).edit().putBoolean("enabled",false).commit();
  c.stopService(new Intent(c,Link.class));state="已停止";listening=false;
 }
 private Notification notification(String text){
  PendingIntent open=PendingIntent.getActivity(this,0,new Intent(this,Main.class),PendingIntent.FLAG_IMMUTABLE);
  PendingIntent stop=PendingIntent.getService(this,1,new Intent(this,Link.class).setAction(STOP),PendingIntent.FLAG_IMMUTABLE);
  return new Notification.Builder(this,"key").setSmallIcon(android.R.drawable.ic_lock_idle_lock)
   .setContentTitle("近钥 · 蓝牙钥匙").setContentText(text).setContentIntent(open)
   .setOngoing(true).setOnlyAlertOnce(true).setShowWhen(false)
   .addAction(new Notification.Action.Builder((android.graphics.drawable.Icon)null,"停止响应",stop).build()).build();
 }
 private void report(String text){
  main.post(()->{if(running&&!text.equals(state)){
   state=text;try{notifications.notify(4,notification(text));}catch(RuntimeException ignored){}
  }});
 }
 private void closeSockets(){
  BluetoothServerSocket s=server;
  for(BluetoothSocket a:peers)try{a.close();}catch(Exception ignored){}
  try{if(s!=null)s.close();}catch(Exception ignored){}
 }
 private final BroadcastReceiver bluetooth=new BroadcastReceiver(){
  public void onReceive(Context c,Intent i){
   if(!BluetoothAdapter.ACTION_STATE_CHANGED.equals(i.getAction()))return;
   int next=i.getIntExtra(BluetoothAdapter.EXTRA_STATE,BluetoothAdapter.ERROR);
   if(next==BluetoothAdapter.STATE_OFF||next==BluetoothAdapter.STATE_TURNING_OFF){
    listening=false;closeSockets();
   }
   synchronized(signal){signal.notifyAll();}
  }
 };
 public IBinder onBind(Intent i){return null;}
 public void onCreate(){
  super.onCreate();prefs=getSharedPreferences(Main.PREFS,0);
  notifications=getSystemService(NotificationManager.class);
  notifications.createNotificationChannel(new NotificationChannel("key","蓝牙钥匙",NotificationManager.IMPORTANCE_LOW));
  adapter=getSystemService(BluetoothManager.class).getAdapter();
 }
 public int onStartCommand(Intent intent,int flags,int id){
  if(intent!=null&&STOP.equals(intent.getAction())){stop(this);return START_NOT_STICKY;}
  if(!wants(this)||!allowed(this)||adapter==null){stopSelf();return START_NOT_STICKY;}
  if(running){
   for(BluetoothSocket a:peers)try{if(!authorized(a.getRemoteDevice())||(intent!=null&&intent.getBooleanExtra("reconnect",false)&&a==session))a.close();}catch(Exception ignored){}
   synchronized(signal){signal.notifyAll();}return START_STICKY;
  }
  try{
   state="正在准备蓝牙服务";startForeground(4,notification(state));
   IntentFilter filter=new IntentFilter(BluetoothAdapter.ACTION_STATE_CHANGED);
   if(Build.VERSION.SDK_INT>=33)registerReceiver(bluetooth,filter,Context.RECEIVER_EXPORTED);
   else registerReceiver(bluetooth,filter);
   registered=true;running=true;
   worker=new Thread(this::listen,"NearKey-Bluetooth");worker.start();
   return START_STICKY;
  }catch(RuntimeException ex){state="启动失败，请确认附近设备权限";stopSelf();return START_NOT_STICKY;}
 }
 private void delay(long ms){
  synchronized(signal){if(running)try{signal.wait(ms);}catch(InterruptedException ignored){}}
 }
 private void listen(){
  long backoff=1000;
  while(running&&wants(this)){
   if(!allowed(this)){report("需要附近设备权限");break;}
   try{
    if(!adapter.isEnabled()){
     report("等待蓝牙开启 · 将自动恢复");delay(30000);backoff=1000;continue;
    }
    try(BluetoothServerSocket s=adapter.listenUsingRfcommWithServiceRecord("NearKey",ID)){
     server=s;if(!running)break;
     listening=true;report("已开启 · 等待电脑验证");
     while(running&&adapter.isEnabled()){
      BluetoothSocket socket=s.accept();
      if(!running||peers.size()>=2||!authorized(socket.getRemoteDevice())){socket.close();continue;}
      backoff=1000;
      peers.add(socket);
      if(!running){peers.remove(socket);socket.close();break;}
      try{clients.execute(()->serve(socket));}
      catch(RejectedExecutionException ex){peers.remove(socket);socket.close();}
     }
    }finally{listening=false;server=null;}
   }catch(Exception ex){
    if(!running)break;
    report("正在恢复蓝牙服务 · "+(backoff/1000)+" 秒后重试");
    delay(backoff);backoff=Math.min(30000,2*backoff);
   }
  }
  if(running)stopSelf();
 }
 private boolean authorized(BluetoothDevice remote){
  return running&&wants(this)&&remote.getBondState()==BluetoothDevice.BOND_BONDED
    &&remote.getAddress().equals(prefs.getString("pc",""));
 }
 private boolean blocked(){
  return prefs.getBoolean("strict",false)&&getSystemService(KeyguardManager.class).isDeviceLocked();
 }
 private synchronized void attach(BluetoothSocket s)throws IOException{
  BluetoothSocket old=session;session=s;
  if(old!=null&&old!=s)try{old.close();}catch(IOException ignored){}
  report("电脑已连接 · 等待验证");
 }
 private synchronized void detach(BluetoothSocket s){
  peers.remove(s);
  if(session==s){session=null;report("已开启 · 等待电脑重连");}
 }
 private ScheduledFuture<?> deadline(BluetoothSocket s){
  return timer.schedule(()->{try{s.close();}catch(IOException ignored){}},6,TimeUnit.SECONDS);
 }
 private void serve(BluetoothSocket socket){
  try(BluetoothSocket s=socket){
   BluetoothDevice remote=s.getRemoteDevice();
   DataInputStream in=new DataInputStream(s.getInputStream());
   OutputStream out=s.getOutputStream();
   byte[] frame=new byte[36];
   ScheduledFuture<?> first=deadline(s);
   try{in.readFully(frame);}finally{first.cancel(false);}
   if(!authorized(remote))return;
   // NK05 negotiates a reusable transport. It never authorizes a sign-in.
   boolean persistent=frame[0]=='N'&&frame[1]=='K'&&frame[2]=='0'&&frame[3]=='5';
   boolean fast=persistent&&prefs.getBoolean("fast",true);
   if(persistent){attach(s);out.write(fast?7:5);out.flush();}
   for(;;){
    if(persistent){
     // A transport-only pulse cannot request or return a signature.
     int head=in.read();if(head<0)return;
     if(head==6&&fast){if(!authorized(remote)||session!=s)return;out.write(6);out.flush();continue;}
     frame[0]=(byte)head;
    }
    ScheduledFuture<?> bound=deadline(s);
    PowerManager.WakeLock lock=getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK,"NearKey:sign");
    try{
     lock.acquire(7000);
     if(persistent)in.readFully(frame,1,35);
     if(!authorized(remote)||(persistent&&session!=s))return;
     if(frame[0]!='N'||frame[1]!='K'||frame[2]!='0'||frame[3]!='1')return;
     if(blocked()){
      out.write(0);out.flush();report("手机已锁定 · 按设置拒绝响应");
     }else{
      KeyStore ks=Main.keys();
      byte[] answer=Wire.answer(frame,(PrivateKey)ks.getKey(Main.ALIAS,null),ks.getCertificate(Main.ALIAS).getPublicKey());
      if(!authorized(remote)||blocked()||(persistent&&session!=s))return;
      out.write(answer);out.flush();
      prefs.edit().putLong("last",System.currentTimeMillis()).apply();
      report(session!=null?"电脑已连接 · 已响应验证":"已响应电脑 · 继续等待验证");
     }
    }finally{
     bound.cancel(false);if(lock.isHeld())lock.release();
    }
    if(!persistent){Thread.sleep(180);return;}
   }
  }catch(Exception ex){if(running&&session==null)report("等待电脑重新连接");}
  finally{detach(socket);}
 }
 public void onDestroy(){
  running=false;listening=false;
  if(registered)unregisterReceiver(bluetooth);
  if(worker!=null)worker.interrupt();
  closeSockets();timer.shutdownNow();clients.shutdownNow();
  synchronized(signal){signal.notifyAll();}
  state=wants(this)?"服务未运行，检查后台权限":"已停止";
  super.onDestroy();
 }
}
