package org.workboard.test

import android.Manifest
import android.app.Activity
import android.app.AlertDialog
import android.content.ContentUris
import android.content.ContentValues
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Bundle
import android.provider.CalendarContract
import android.provider.CalendarContract.Calendars
import android.provider.CalendarContract.Events
import android.provider.CalendarContract.Reminders
import android.util.Base64
import android.view.View
import android.webkit.JavascriptInterface
import android.webkit.WebView
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.view.ViewCompat
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsCompat.Type
import java.util.TimeZone
import kotlin.concurrent.thread
import org.json.JSONObject

class MainActivity : TauriActivity() {
  private var web: WebView? = null
  private var keyboard = false
  private var waiting: JSONObject? = null
  private val calendarAccess = arrayOf(Manifest.permission.READ_CALENDAR, Manifest.permission.WRITE_CALENDAR)
  private val askCalendar = registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { given ->
    waiting?.let { if (given.values.all { ok -> ok }) saveEvent(it) else openCalendarApp(it) }
    waiting = null
  }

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

  // Appointments. With permission they go straight into a calendar that the person picks, including the reminder.
  // Without it, the calendar app opens with the appointment filled in.
  private fun tellCalendar(o: JSONObject, result: String, event: Long = 0, name: String = "") {
    val r = JSONObject().put("result", result).put("card", o.getString("card")).put("event", event).put("name", name).put("title", o.getString("title")).put("begin", o.getLong("begin"))
    runOnUiThread { web?.evaluateJavascript("window.androidCalendar?.($r)", null) }
  }

  private fun openCalendarApp(o: JSONObject) {
    val form = Intent(Intent.ACTION_INSERT).setData(Events.CONTENT_URI)
      .putExtra(Events.TITLE, o.getString("title")).putExtra(Events.EVENT_LOCATION, o.optString("place")).putExtra(Events.DESCRIPTION, o.optString("notes"))
      .putExtra(CalendarContract.EXTRA_EVENT_BEGIN_TIME, o.getLong("begin")).putExtra(CalendarContract.EXTRA_EVENT_END_TIME, o.getLong("end"))
      .putExtra(CalendarContract.EXTRA_EVENT_ALL_DAY, o.getBoolean("all"))
    tellCalendar(o, if (runCatching { startActivity(form) }.isSuccess) "opened" else "failed")
  }

  private fun values(o: JSONObject) = ContentValues().apply {
    put(Events.TITLE, o.getString("title"))
    put(Events.EVENT_LOCATION, o.optString("place"))
    put(Events.DESCRIPTION, o.optString("notes"))
    put(Events.DTSTART, o.getLong("begin"))
    put(Events.DTEND, o.getLong("end"))
    put(Events.ALL_DAY, if (o.getBoolean("all")) 1 else 0)
    put(Events.EVENT_TIMEZONE, if (o.getBoolean("all")) "UTC" else TimeZone.getDefault().id)
  }

  private fun setReminder(event: Long, o: JSONObject) {
    contentResolver.delete(Reminders.CONTENT_URI, "${Reminders.EVENT_ID} = ?", arrayOf("$event"))
    if (o.getInt("remind") < 0) return
    contentResolver.insert(Reminders.CONTENT_URI, ContentValues().apply {
      put(Reminders.EVENT_ID, event)
      put(Reminders.MINUTES, o.getInt("remind"))
      put(Reminders.METHOD, Reminders.METHOD_ALERT)
    })
  }

  // Changes the event that this appointment made earlier. Only when it still has the same title or start,
  // so that it can never overwrite an unrelated event.
  private fun updateEvent(o: JSONObject): Boolean {
    val saved = o.optJSONObject("saved") ?: return false
    val id = saved.getLong("event")
    val same = contentResolver.query(Events.CONTENT_URI, arrayOf(Events.TITLE, Events.DTSTART), "${Events._ID} = ? AND ${Events.DELETED} = 0", arrayOf("$id"), null)
      ?.use { it.moveToFirst() && (it.getString(0) == saved.getString("title") || it.getLong(1) == saved.getLong("begin")) } ?: false
    if (!same || contentResolver.update(ContentUris.withAppendedId(Events.CONTENT_URI, id), values(o), null, null) == 0) return false
    setReminder(id, o)
    tellCalendar(o, "updated", id)
    return true
  }

  private fun saveEvent(o: JSONObject) = thread {
    runCatching {
      if (updateEvent(o)) return@thread
      val calendars = mutableListOf<Pair<Long, String>>()
      contentResolver.query(Calendars.CONTENT_URI, arrayOf(Calendars._ID, Calendars.CALENDAR_DISPLAY_NAME, Calendars.ACCOUNT_NAME),
        "${Calendars.CALENDAR_ACCESS_LEVEL} >= ${Calendars.CAL_ACCESS_CONTRIBUTOR} AND ${Calendars.VISIBLE} = 1", null, null)?.use {
        while (it.moveToNext()) {
          val name = it.getString(1) ?: "Calendar"
          val account = it.getString(2) ?: ""
          calendars += it.getLong(0) to if (account.isEmpty() || account == name) name else "$name ($account)"
        }
      }
      runOnUiThread { if (calendars.isEmpty()) openCalendarApp(o) else pickCalendar(o, calendars) }
    }.onFailure { tellCalendar(o, "failed") }
  }

  private fun pickCalendar(o: JSONObject, calendars: List<Pair<Long, String>>) {
    AlertDialog.Builder(this).setTitle("Save to which calendar?")
      .setItems((calendars.map { it.second } + "Open the calendar app instead").toTypedArray()) { _, n ->
        if (n == calendars.size) openCalendarApp(o)
        else thread {
          runCatching {
            val event = ContentUris.parseId(contentResolver.insert(Events.CONTENT_URI, values(o).apply { put(Events.CALENDAR_ID, calendars[n].first) })!!)
            setReminder(event, o)
            tellCalendar(o, "saved", event, calendars[n].second)
          }.onFailure { tellCalendar(o, "failed") }
        }
      }
      .setOnCancelListener { tellCalendar(o, "cancelled") }
      .show()
  }

  // Exports: the person picks the place in Android's own "save as" screen,
  // so the app needs no permission to use the phone's storage.
  // The functions below only work for Workboard's own page. lib.rs also keeps every other page out of the app.
  private fun forWorkboard(action: () -> Unit) = runOnUiThread {
    val page = Uri.parse(web?.url ?: "")
    if (page.scheme == "http" && page.authority == "tauri.localhost") action()
  }

  inner class Files {
    // Links open in the browser, and only web pages do.
    @JavascriptInterface
    fun open(link: String) = forWorkboard {
      val uri = Uri.parse(link)
      if (uri.scheme == "http" || uri.scheme == "https")
        runCatching { startActivity(Intent(Intent.ACTION_VIEW, uri).addCategory(Intent.CATEGORY_BROWSABLE)) }
    }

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
    fun calendar(data: String) {
      val o = runCatching { JSONObject(data) }.getOrNull() ?: return
      forWorkboard {
        if (calendarAccess.all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }) saveEvent(o)
        else { waiting = o; askCalendar.launch(calendarAccess) }
      }
    }

    @JavascriptInterface
    fun save(name: String, type: String, data: String) {
      val bytes = runCatching { Base64.decode(data, Base64.DEFAULT) }.getOrNull() ?: return run { tell("failed") }
      val ask = Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType(type).putExtra(Intent.EXTRA_TITLE, name)
      forWorkboard {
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
