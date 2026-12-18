package local.nearkey.pc;
import android.app.*;
import android.os.*;
import android.bluetooth.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.*;
import android.view.*;
import android.widget.*;
import android.security.keystore.*;
import java.security.*;
import java.security.spec.*;
import java.util.*;
public class Main extends Activity {
 static final String ALIAS="NearKey.p256.1",PREFS="binding";
 static final int GREEN=0xff00675c,NAVY=0xff132c32;
 LinearLayout layout;Spinner spinner;TextView status;CheckBox strict,boot;TextView detail;
 ArrayList<BluetoothDevice> devices=new ArrayList<>();
 Handler h=new Handler(Looper.getMainLooper());
 SharedPreferences prefs;
 int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
 TextView line(String s,int size,int color,boolean bold){
  TextView t=new TextView(this);t.setText(s);t.setTextSize(size);t.setTextColor(color);t.setPadding(0,dp(6),0,dp(5));
  if(bold)t.setTypeface(Typeface.DEFAULT_BOLD);layout.addView(t);return t;
 }
 void button(String s,View.OnClickListener click,boolean primary){
  Button b=new Button(this);b.setText(s);b.setTextSize(16);b.setTextColor(primary?Color.WHITE:GREEN);
  android.graphics.drawable.GradientDrawable bg=new android.graphics.drawable.GradientDrawable();
  bg.setColor(primary?GREEN:0xffe1efec);bg.setCornerRadius(dp(14));b.setBackground(bg);
  LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,dp(50));lp.topMargin=dp(9);layout.addView(b,lp);b.setOnClickListener(click);
 }
 static KeyStore keys()throws Exception{
  KeyStore k=KeyStore.getInstance("AndroidKeyStore");k.load(null);return k;
 }
 String fp()throws Exception{
  KeyStore k=keys();
  if(!k.containsAlias(ALIAS)){
   KeyPairGenerator g=KeyPairGenerator.getInstance("EC","AndroidKeyStore");
   g.initialize(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_SIGN)
    .setAlgorithmParameterSpec(new ECGenParameterSpec("secp256r1")).setDigests(KeyProperties.DIGEST_SHA256).build());g.generateKeyPair();
  }
  byte[] b=MessageDigest.getInstance("SHA-256").digest(Wire.publicXY(k.getCertificate(ALIAS).getPublicKey()));
  StringBuilder sb=new StringBuilder();
  for(int i=0;i<6;i++){if(i==2||i==4)sb.append("  ");sb.append(String.format(Locale.US,"%02X",b[i]));}return sb.toString();
 }
 boolean allowed(){return Build.VERSION.SDK_INT<31||checkSelfPermission("android.permission.BLUETOOTH_CONNECT")==PackageManager.PERMISSION_GRANTED;}
 void refresh(){
  if(!allowed()){status.setText("请允许“附近的设备”权限");return;}
  devices.clear();ArrayList<String> labels=new ArrayList<>();int sel=0;
  try{
   BluetoothAdapter a=getSystemService(BluetoothManager.class).getAdapter();
   if(a==null||!a.isEnabled()){status.setText("请先开启蓝牙");spinner.setAdapter(null);return;}
   for(BluetoothDevice d:a.getBondedDevices()){
    if(d.getAddress().equals(prefs.getString("pc","")))sel=devices.size();
    else if(!prefs.contains("pc")&&d.getBluetoothClass()!=null&&d.getBluetoothClass().getMajorDeviceClass()==BluetoothClass.Device.Major.COMPUTER)sel=devices.size();
    devices.add(d);labels.add(d.getName()+"  ·  "+d.getAddress().substring(12));
   }
   if(labels.isEmpty())labels.add("请先在系统蓝牙设置中配对电脑");
   ArrayAdapter<String> data=new ArrayAdapter<>(this,android.R.layout.simple_spinner_item,labels);
   data.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);spinner.setAdapter(data);spinner.setSelection(sel);
  }catch(Exception ex){status.setText("蓝牙设备列表不可用");}
 }
 void begin(View v){
  int i=spinner.getSelectedItemPosition();if(i<0||i>=devices.size()){refresh();return;}
  BluetoothDevice d=devices.get(i);
  new AlertDialog.Builder(this).setTitle("允许 "+d.getName()+" 请求解锁？")
   .setMessage(strict.isChecked()?"只有手机已经解锁时才会响应电脑。":"即使手机锁屏，也会自动响应。蓝牙可穿墙，附近的人可能唤醒并进入你的电脑。")
   .setNegativeButton("取消",null).setPositiveButton("允许并开启",(a,b)->{
    prefs.edit().putString("pc",d.getAddress()).putString("name",d.getName()).putBoolean("strict",strict.isChecked())
     .putBoolean("enabled",true).putBoolean("boot",boot.isChecked()).commit();
    Link.start(this);
   }).show();
 }
 Runnable update=new Runnable(){public void run(){
  if(allowed())status.setText(Link.state);
  boolean enabled=Link.wants(Main.this);
  long last=prefs.getLong("last",0);
  String time=last==0?"暂无记录":new java.text.SimpleDateFormat("MM-dd HH:mm:ss",Locale.getDefault()).format(new java.util.Date(last));
  boolean exempt=getSystemService(PowerManager.class).isIgnoringBatteryOptimizations(getPackageName());
  detail.setText((enabled?"已授权  ·  "+prefs.getString("name","本机"):"尚未开启蓝牙钥匙")+"\n上次签名  ·  "+time+"\n后台省电  ·  "+(exempt?"已豁免":"请检查系统限制"));
  h.postDelayed(this,1000);
 }};
 void settings(Intent i){
  try{startActivity(i);}catch(Exception ex){
   try{startActivity(new Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS,android.net.Uri.parse("package:"+getPackageName())));}catch(Exception ignored){}
  }
 }
 public void onCreate(Bundle b){
  super.onCreate(b);prefs=getSharedPreferences(PREFS,0);
  ScrollView scroll=new ScrollView(this);scroll.setBackgroundColor(0xfff5f9f8);scroll.setFitsSystemWindows(true);
  layout=new LinearLayout(this);layout.setOrientation(LinearLayout.VERTICAL);layout.setPadding(dp(24),dp(38),dp(24),dp(42));
  scroll.addView(layout);setContentView(scroll);
  line("NEARKEY    /    0.5.2",13,GREEN,true);line("近钥",34,NAVY,true);
  status=line("未开启",16,GREEN,true);detail=line("",14,0xff536a70,false);
  line("01    选择已配对的电脑",17,NAVY,true);
  spinner=new Spinner(this);layout.addView(spinner,new LinearLayout.LayoutParams(-1,dp(54)));
  line("先在系统蓝牙设置里完成配对。只选择你自己的电脑。",14,0xff536a70,false);
  strict=new CheckBox(this);strict.setText("仅在手机已解锁时响应");strict.setChecked(prefs.getBoolean("strict",false));layout.addView(strict);
  strict.setOnCheckedChangeListener((v,checked)->{
   if(!checked&&Link.wants(this)&&prefs.getBoolean("strict",false)){
    strict.setChecked(true);
    new AlertDialog.Builder(this).setTitle("允许锁屏时响应？").setMessage("在蓝牙范围内，其他人也可能唤醒并进入电脑。").setNegativeButton("取消",null)
    .setPositiveButton("允许",(a,b1)->{prefs.edit().putBoolean("strict",false).apply();strict.setChecked(false);}).show();
   }else prefs.edit().putBoolean("strict",checked).apply();
  });
  boot=new CheckBox(this);boot.setText("重启手机后自动恢复（首次解锁后）");
  boot.setChecked(prefs.getBoolean("boot",true));layout.addView(boot);
  boot.setOnCheckedChangeListener((v,checked)->prefs.edit().putBoolean("boot",checked).apply());
  button("开启 / 更新蓝牙钥匙",this::begin,true);
  button("停止响应",v->{Link.stop(this);},false);
  button("打开蓝牙设置",v->startActivity(new Intent(android.provider.Settings.ACTION_BLUETOOTH_SETTINGS)),false);
  line("\n02    核对密钥指纹",17,NAVY,true);
  try{line(fp(),23,GREEN,true).setTypeface(Typeface.MONOSPACE);}catch(Exception ex){line("无法生成手机密钥",16,Color.RED,false);}
  line("在电脑上点「绑定并测试」，两边指纹一致才确认。密钥保存在本机，不需要在手机上输入 Windows 密码。",15,NAVY,false);
  line("\n03    后台运行",17,NAVY,true);
  line("将近钥的自启动设为允许，省电策略设为无限制。关闭蓝牙后会等待重新开启。手动停止后，重启也不会自动恢复。",14,0xff536a70,false);
  CheckBox fast=new CheckBox(this);fast.setText("低延迟模式（可能增加耗电）");
  fast.setChecked(prefs.getBoolean("fast",true));layout.addView(fast);
  line("空闲时约每 12 秒与电脑互发一个保活字节，无需签名。关闭后仍会保持蓝牙连接。",14,0xff536a70,false);
  fast.setOnCheckedChangeListener((v,on)->{
   prefs.edit().putBoolean("fast",on).apply();
   if(Link.wants(this)&&allowed())try{
    startForegroundService(new Intent(this,Link.class).putExtra("reconnect",true));
   }catch(RuntimeException ignored){Link.state="设置已保存，下次连接时生效";}
  });
  button("自启动管理",v->settings(new Intent("miui.intent.action.OP_AUTO_START").addCategory(Intent.CATEGORY_DEFAULT)),false);
  button("应用与省电设置",v->settings(new Intent(android.provider.Settings.ACTION_APPLICATION_DETAILS_SETTINGS,android.net.Uri.parse("package:"+getPackageName()))),false);
  if(Build.VERSION.SDK_INT>=31&&!allowed())requestPermissions(Build.VERSION.SDK_INT>=33?new String[]{"android.permission.BLUETOOTH_CONNECT","android.permission.POST_NOTIFICATIONS"}:new String[]{"android.permission.BLUETOOTH_CONNECT"},3);
 }
 public void onRequestPermissionsResult(int c,String[] p,int[] r){super.onRequestPermissionsResult(c,p,r);refresh();}
 protected void onResume(){super.onResume();refresh();if(Link.wants(this)&&!Link.listening)Link.start(this);h.post(update);}
 protected void onPause(){h.removeCallbacks(update);super.onPause();}
}
