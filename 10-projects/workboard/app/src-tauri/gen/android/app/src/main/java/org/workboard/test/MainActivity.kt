package org.workboard.test

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.util.Base64
import android.view.View
import android.webkit.JavascriptInterface
import android.webkit.WebView
import androidx.activity.enableEdgeToEdge
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsCompat.Type
import kotlin.concurrent.thread

class MainActivity : TauriActivity() {
  private var web: WebView? = null
  private var keyboard = false

  override fun onCreate(savedInstanceState: Bundle?) {
    enableEdgeToEdge()
    super.onCreate(savedInstanceState)
    // Keeps the board clear of the system bars, the camera cutout and the keyboard.
    ViewCompat.setOnApplyWindowInsetsListener(findViewById<View>(android.R.id.content)) { view, insets ->
      val i = insets.getInsets(Type.systemBars() or Type.displayCutout() or Type.ime())
      view.setPadding(i.left, i.top, i.right, i.bottom)
      val open = insets.isVisible(Type.ime())
      if (open != keyboard) {
        keyboard = open
        web?.evaluateJavascript("window.androidKeyboard?.($open)", null)
      }
      WindowInsetsCompat.CONSUMED
    }
  }

  override fun onWebViewCreate(webView: WebView) {
    web = webView
    webView.addJavascriptInterface(Files(), "AndroidFiles")
  }

  private fun tell(result: String) = runOnUiThread { web?.evaluateJavascript("window.androidSaved?.('$result')", null) }

  // Exports: the person picks the place in Android's own "save as" screen,
  // so the app needs no permission to use the phone's storage.
  inner class Files {
    // Colours the area behind the status bar like the page.
    @JavascriptInterface
    fun theme(dark: Boolean) = runOnUiThread {
      findViewById<View>(android.R.id.content).setBackgroundColor(if (dark) 0xFF1D2327.toInt() else 0xFFF8FAFB.toInt())
      WindowCompat.getInsetsController(window, window.decorView).apply {
        isAppearanceLightStatusBars = !dark
        isAppearanceLightNavigationBars = !dark
      }
    }

    @JavascriptInterface
    fun save(name: String, type: String, data: String) {
      val bytes = runCatching { Base64.decode(data, Base64.DEFAULT) }.getOrNull() ?: return run { tell("failed") }
      val ask = Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType(type).putExtra(Intent.EXTRA_TITLE, name)
      runOnUiThread {
        runCatching {
          launchActivityForResult(ask) { result ->
            val uri = result?.data?.data
            if (result?.resultCode != Activity.RESULT_OK || uri == null) tell("cancelled")
            else thread {
              val saved = runCatching { contentResolver.openOutputStream(uri, "wt")!!.use { it.write(bytes) } }.isSuccess
              tell(if (saved) "ok" else "failed")
            }
          }
        }.onFailure { tell("failed") }
      }
    }
  }
}
