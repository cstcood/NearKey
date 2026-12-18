package local.nearkey.pc;
import android.content.*;
public final class Restore extends BroadcastReceiver{
 public void onReceive(Context c,Intent intent){
  String action=intent.getAction();
  if(!Intent.ACTION_BOOT_COMPLETED.equals(action)&&!Intent.ACTION_MY_PACKAGE_REPLACED.equals(action))return;
  if(!Link.wants(c))return;
  if(Intent.ACTION_BOOT_COMPLETED.equals(action)&&!c.getSharedPreferences(Main.PREFS,0).getBoolean("boot",true))return;
  Link.start(c);
 }
}
