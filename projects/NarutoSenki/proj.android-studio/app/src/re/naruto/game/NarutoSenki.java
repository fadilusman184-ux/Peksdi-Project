package re.naruto.game;

import android.content.Context;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.WindowManager;
import android.net.Uri;
import android.widget.FrameLayout;
import android.widget.VideoView;
import android.media.MediaPlayer;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

import org.cocos2dx.lib.Cocos2dxActivity;
import org.cocos2dx.lib.Cocos2dxGLSurfaceView;

public class NarutoSenki extends Cocos2dxActivity{
    private static NarutoSenki instance;
    private VideoView luaVideoView;
	protected void onCreate(Bundle savedInstanceState){
		super.onCreate(savedInstanceState);
        instance = this;
		getWindow().setFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON, WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
	}

    // Lua video bridge. Gradle copies projects/NarutoSenki/Resources/* into APK assets root.
    public static void playVideo(final String assetPath, final boolean loop) {
        if (instance == null) return;
        instance.runOnUiThread(new Runnable() { public void run() {
            try {
                String clean = assetPath.startsWith("assets/") ? assetPath.substring(7) : assetPath;
                String fileName = clean.replace("/", "_").replace("\\", "_");
                File out = new File(instance.getCacheDir(), fileName);
                InputStream in = instance.getAssets().open(clean);
                FileOutputStream fos = new FileOutputStream(out);
                byte[] buffer = new byte[8192]; int n;
                while ((n = in.read(buffer)) > 0) fos.write(buffer, 0, n);
                in.close(); fos.close();
                FrameLayout root = (FrameLayout) instance.findViewById(android.R.id.content);
                if (instance.luaVideoView != null) {
                    root.removeView(instance.luaVideoView);
                    instance.luaVideoView.stopPlayback();
                }
                VideoView view = new VideoView(instance);
                instance.luaVideoView = view;
                FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT);
                // Keep the video surface behind the Cocos2d game surface so
                // Lua sprites, buttons and character previews remain visible.
                view.setZOrderOnTop(false);
                root.addView(view, 0, params);
                view.setVideoURI(Uri.fromFile(out));
                view.setOnPreparedListener(new MediaPlayer.OnPreparedListener() {
                    public void onPrepared(MediaPlayer player) { player.setLooping(loop); }
                });
                view.setOnErrorListener(new MediaPlayer.OnErrorListener() {
                    public boolean onError(MediaPlayer mp, int what, int extra) {
                        android.util.Log.e("LuaVideo", "MP4 playback error: " + what + "," + extra);
                        return true;
                    }
                });
                view.start();
            } catch (Exception e) {
                android.util.Log.e("LuaVideo", "Cannot open video asset: " + assetPath, e);
            }
        }});
    }
    public static void stopVideo() { if (instance != null) instance.runOnUiThread(new Runnable() { public void run() {
        if (instance.luaVideoView != null) {
            FrameLayout root = (FrameLayout) instance.findViewById(android.R.id.content);
            root.removeView(instance.luaVideoView);
            instance.luaVideoView.stopPlayback();
            instance.luaVideoView = null;
        }
    }}); }
    public static void pauseVideo() { if (instance != null) instance.runOnUiThread(new Runnable() { public void run() { if (instance.luaVideoView != null) instance.luaVideoView.pause(); }}); }
    public static void resumeVideo() { if (instance != null) instance.runOnUiThread(new Runnable() { public void run() { if (instance.luaVideoView != null) instance.luaVideoView.start(); }}); }

	public Cocos2dxGLSurfaceView onCreateGLSurfaceView() {
		return new LuaGLSurfaceView(this);
	}

     static {
         System.loadLibrary("cocos2dcpp");
     }
}

class LuaGLSurfaceView extends Cocos2dxGLSurfaceView{

	public LuaGLSurfaceView(Context context){
		super(context);
	}

	public boolean onKeyDown(int keyCode, KeyEvent event) {
		// exit program when key back is entered
		if (keyCode == KeyEvent.KEYCODE_BACK) {
			android.os.Process.killProcess(android.os.Process.myPid());
		}
		return super.onKeyDown(keyCode, event);
	}
}
