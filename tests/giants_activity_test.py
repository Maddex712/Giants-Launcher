"""Exercise Android lifecycle branches without changing the device grant or crashing a game.

Compile the relevant production methods unchanged on the host. The services below are test
doubles, so this tests branching and messages only, never physical UI or the Android framework.
"""
from pathlib import Path
import subprocess
import tempfile

sources = Path(__file__).resolve().parents[1] / 'android/src/org/arkeyan/launcher'
start = (sources / 'StartActivity.java').read_text()
launcher = (sources / 'LauncherActivity.java').read_text()
game = (sources / 'GiantsActivity.java').read_text()


def block(code, marker):
    begin = code.index(marker)
    level = 0
    for i in range(code.index('{', begin), len(code)):
        level += (code[i] == '{') - (code[i] == '}')
        if level == 0:
            return code[begin:i+1]
    raise ValueError(marker)


methods = '\n'.join(block(start, marker) for marker in (
    'protected void onCreate(', 'protected void onResume(',
    'protected void onActivityResult(', 'private boolean hasAccess(', 'private void explain('))
recovery = block(launcher[launcher.index('// On an actual launcher crash'):],
                 'if (android.os.Build.VERSION.SDK_INT >= 30)')
back = block(game, 'public void onBackPressed(')
harness = r'''
class Base {
  static class Bundle {}
  static class Intent {}
  void onCreate(Bundle b) {}
  void onActivityResult(int r,int s,Intent i) {}
  void onResume() {}
}
class android {
  static class os { static class Build { static class VERSION { static int SDK_INT=33; } } }
  static class app {
    static class Application { static String getProcessName(){ return "launcher"; } }
    record ApplicationExitInfo(String getProcessName,int getReason,long getTimestamp) {
      static final int REASON_CRASH=4,REASON_CRASH_NATIVE=5,REASON_ANR=6;
    }
    static class ActivityManager {
      ApplicationExitInfo[] history;
      ApplicationExitInfo[] getHistoricalProcessExitReasons(String name,int pid,int limit){
        if(history==null) throw new RuntimeException();
        return history;
      }
    }
  }
  static class content {
    static class SharedPreferences {
      long handled;
      long getLong(String k,long fallback){return handled;}
      SharedPreferences edit(){return this;}
      SharedPreferences putLong(String k,long v){handled=v;return this;}
      boolean commit(){return true;}
    }
  }
  static class widget {
    static class Toast {
      static final int LENGTH_SHORT=0;
      static Toast makeText(Probe app,String msg,int length){app.message=msg;return new Toast();}
      void show(){}
    }
  }
}
public class Probe extends Base {
  static final int MODE_PRIVATE=0, REQUEST=1;
  static class Manifest { static class permission {static String WRITE_EXTERNAL_STORAGE="write";} }
  static class PackageManager {static int PERMISSION_GRANTED=0;}
  static class Build extends android.os.Build {}
  static class Environment {static boolean allowed; static boolean isExternalStorageManager(){return allowed;}}
  int checkSelfPermission(String k){return -1;}
  boolean asked, started, recoveryMode, customMenu, linked, mBrokenLibraries;
  Object cinema;
  Runnable retry;
  String message="";
  int asks, preparations, posts;
  android.app.ActivityManager manager=new android.app.ActivityManager();
  android.content.SharedPreferences prefs=new android.content.SharedPreferences();
  android.app.ActivityManager getSystemService(Class<?> type){return manager;}
  android.content.SharedPreferences getSharedPreferences(String k,int m){return prefs;}
  void set(String k,String v){assert k.equals("GIANTS_RECOVERY") && v.equals("1");recoveryMode=true;}
  String getPackageName(){return "test";}
  void ask(){asked=true;asks++;}
  void prepare(){if(!started){started=true;preparations++;}}
  void show(String m,String b,Runnable action){message=m;retry=action;}
  void endMovie(){cinema=null;}
  boolean isFinishing(){return false;}
  boolean postBack(){posts++;return true;}
  boolean quickPanel(int n){return false;}
  void dismissLoading(){}
  METHODS
  BACK_HANDLER
  void recover(){ recoveryMode=false; RECOVERY_HANDLER }
  public static void main(String[] args){
    Probe p=new Probe();p.onCreate(null);p.onResume();
    assert p.asks==1 && !p.started;
    p.onActivityResult(REQUEST,0,null);
    assert p.message.contains("Allow") && p.retry!=null && !p.started;
    p.retry.run();assert p.asks==2;
    Environment.allowed=true;
    p.onResume();p.onActivityResult(REQUEST,0,null);
    assert p.preparations==1;
    System.out.println("PASS denied storage waits, offers retry, then prepares after permission");
    p.onBackPressed();
    assert p.posts==0 && p.message.contains("game menu key");
    p.linked=true;p.onBackPressed();assert p.posts==1;
    System.out.println("PASS missing menu handler gives instructions without sending a key");
    p.recover();assert !p.recoveryMode;
    for (int reason:new int[]{4,5,6}){
      p.manager.history=new android.app.ApplicationExitInfo[]{
        new android.app.ApplicationExitInfo("launcher:game",4,20),
        new android.app.ApplicationExitInfo("launcher",reason,reason)};
      p.recover();assert p.recoveryMode && p.prefs.handled==reason;
      p.recover();assert !p.recoveryMode;
    }
    p.manager.history=new android.app.ApplicationExitInfo[]{
      new android.app.ApplicationExitInfo("launcher",10,10),
      new android.app.ApplicationExitInfo("launcher",4,9)};
    p.recover();assert !p.recoveryMode;
    System.out.println("PASS crash, native crash and ANR trigger once. Clean exit, unrelated process and absent history ignored");
  }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'Probe.java'
    src.write_text(harness.replace('METHODS', methods).replace('BACK_HANDLER', back)
                   .replace('RECOVERY_HANDLER', recovery))
    subprocess.run(['javac', str(src)], check=True)
    subprocess.run(['java', '-ea', '-cp', tmp, 'Probe'], check=True)
