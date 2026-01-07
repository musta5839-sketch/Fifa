package com.native.generated;
import android.app.Activity;
import android.os.Bundle;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

public class MainActivity extends Activity implements SurfaceHolder.Callback {
    static { System.loadLibrary("native-lib"); }

    private SurfaceView surfaceView;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        setContentView(surfaceView);
    }

    @Override
    public void surfaceCreated(SurfaceHolder holder) {
        nativeInit();
        new Thread(() -> {
            while (true) {
                nativeRender();
            }
        }).start();
    }

    @Override
    public void surfaceChanged(SurfaceHolder h, int f, int w, int height) { }
    @Override
    public void surfaceDestroyed(SurfaceHolder h) { }

    public native void nativeInit();
    public native void nativeRender();
}