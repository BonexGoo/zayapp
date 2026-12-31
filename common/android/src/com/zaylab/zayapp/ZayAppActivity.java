package com.zaylab.zayapp;

import android.content.Intent;
import android.os.Bundle;
import java.util.concurrent.atomic.AtomicReference;
import org.qtproject.qt.android.bindings.QtActivity;

/** Android UI 스레드는 요청만 저장하고 실제 전환은 ZayApp의 뷰 스레드에서 수행한다. */
public final class ZayAppActivity extends QtActivity {
    private static final AtomicReference<String> pending = new AtomicReference<>();

    private static void receive(Intent intent) {
        if (intent == null || !Intent.ACTION_VIEW.equals(intent.getAction())
                || (intent.getFlags() & Intent.FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY) != 0) return;
        String value = ZayAppLink.parse(intent.getDataString());
        if (value != null) pending.set(value);
    }

    @Override public void onCreate(Bundle state) {
        // Qt가 onCreate 도중 C++ main을 시작할 수 있으므로 먼저 링크를 전달한다.
        Intent intent = getIntent();
        if (intent != null && Intent.ACTION_VIEW.equals(intent.getAction())) {
            if (state == null) receive(intent);
            // URL과 외부 extras를 Qt의 실행 인수로 재해석하지 않는다.
            setIntent(new Intent(Intent.ACTION_MAIN));
        }
        super.onCreate(state);
    }

    @Override protected void onNewIntent(Intent intent) {
        if (Intent.ACTION_VIEW.equals(intent.getAction())) {
            receive(intent);
            // Qt URL 핸들러와 중복 실행하지 않는다.
            intent = new Intent(Intent.ACTION_MAIN);
        }
        super.onNewIntent(intent);
    }

    // JNI에서 한 번에 읽어 다른 요청의 app과 url이 섞이지 않게 한다.
    public static String takeLaunch() {
        return pending.getAndSet(null);
    }
}
