package photobadge.app

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.media.AudioAttributes
import android.media.AudioManager
import android.media.Ringtone
import android.media.RingtoneManager
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.PowerManager
import android.os.VibrationAttributes
import android.os.VibrationEffect
import android.os.Vibrator
import android.widget.Switch

/** Keeps the processor on while the screen is off, long enough to answer the badge. */
fun Context.stayAwake(ms: Long) =
    getSystemService(PowerManager::class.java).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "PhotoBadge:answer").acquire(ms)

/** Rings the phone at full alarm volume, also when it is on silent. Call it on the main thread. */
class Ringer(private val context: Context) {
    private val audio = context.getSystemService(AudioManager::class.java)
    private val vibrator = context.getSystemService(Vibrator::class.java)
    private val notifications = context.getSystemService(NotificationManager::class.java)
    private val main = Handler(Looper.getMainLooper())
    private var tone: Ringtone? = null
    private var volume = 0
    private val badgeWentQuiet = Runnable { stop() }
    private val tooLong = Runnable { found() }

    var ringing = false
        private set

    /** Someone stopped the sound on the phone. The badge hears this with the next answer. */
    @Volatile var found = false
        private set

    /** The badge repeats its question about three times a second. */
    fun asked(ring: Boolean) {
        if (!ring) {
            found = false
            stop()
        } else if (!found) {
            start()
            main.removeCallbacks(badgeWentQuiet)
            main.postDelayed(badgeWentQuiet, 5_000)
        }
    }

    fun found() {
        if (!ringing) return
        found = true
        stop()
    }

    private fun start() {
        if (ringing) return
        ringing = true
        volume = audio.getStreamVolume(AudioManager.STREAM_ALARM)
        runCatching { audio.setStreamVolume(AudioManager.STREAM_ALARM, audio.getStreamMaxVolume(AudioManager.STREAM_ALARM), 0) }
        val sound = RingtoneManager.getDefaultUri(RingtoneManager.TYPE_ALARM) ?: RingtoneManager.getDefaultUri(RingtoneManager.TYPE_RINGTONE)
        tone = RingtoneManager.getRingtone(context, sound)?.apply {
            audioAttributes = AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_ALARM).build()
            isLooping = true
            play()
        }
        vibrator.vibrate(VibrationEffect.createWaveform(longArrayOf(0, 600, 400), 0), VibrationAttributes.createForUsage(VibrationAttributes.USAGE_ALARM))
        notifications.notify(RING_NOTE, FinderService.ringNote(context))
        main.postDelayed(tooLong, 60_000)
    }

    private fun stop() {
        if (!ringing) return
        ringing = false
        main.removeCallbacks(tooLong)
        main.removeCallbacks(badgeWentQuiet)
        tone?.stop()
        tone = null
        vibrator.cancel()
        runCatching { audio.setStreamVolume(AudioManager.STREAM_ALARM, volume, 0) }
        notifications.cancel(RING_NOTE)
    }

    private companion object {
        const val RING_NOTE = 2
    }
}

/** Holds the connection to the badge while the app is not open. */
class FinderService : Service() {
    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, id: Int): Int {
        val session = Session.of(this)
        when (intent?.action) {
            FOUND -> session.ringer.found()
            STOP -> {
                session.stays = false
                if (!session.visible) session.disconnect() else session.screen?.changed()
            }
        }
        if (!session.stays) {
            stopSelf()
            return START_NOT_STICKY
        }
        try {
            startForeground(STAY_NOTE, stayNote(this), ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE)
        } catch (e: RuntimeException) {
            android.util.Log.e(TAG, "Android refused the background connection", e)
            stopSelf()
            return START_NOT_STICKY
        }
        if (!session.visible) session.awaitBadge()
        return START_STICKY
    }

    companion object {
        private const val STAY_NOTE = 1
        private const val FOUND = "found"
        private const val STOP = "stop"

        fun start(context: Context) {
            context.startForegroundService(Intent(context, FinderService::class.java))
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, FinderService::class.java))
        }

        fun ringNote(context: Context) = note(context, "ring", "Ringing", NotificationManager.IMPORTANCE_HIGH)
            .setContentTitle("Your badge is looking for this phone")
            .setCategory(Notification.CATEGORY_ALARM)
            .addAction(action(context, "Found it", FOUND))
            .setDeleteIntent(intent(context, FOUND))
            .build()

        private fun stayNote(context: Context) = note(context, "stay", "Background connection", NotificationManager.IMPORTANCE_LOW)
            .setContentTitle("Your badge can find this phone")
            .setOngoing(true)
            .addAction(action(context, "Turn off", STOP))
            .build()

        private fun note(context: Context, channel: String, name: String, importance: Int): Notification.Builder {
            context.getSystemService(NotificationManager::class.java)
                .createNotificationChannel(NotificationChannel(channel, name, importance).apply { setSound(null, null) })
            val open = PendingIntent.getActivity(context, 0, Intent(context, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
            return Notification.Builder(context, channel).setSmallIcon(R.drawable.icon_front).setContentIntent(open)
                .setForegroundServiceBehavior(Notification.FOREGROUND_SERVICE_IMMEDIATE)
        }

        private fun intent(context: Context, action: String) =
            PendingIntent.getService(context, 0, Intent(context, FinderService::class.java).setAction(action), PendingIntent.FLAG_IMMUTABLE)

        private fun action(context: Context, text: String, action: String) =
            Notification.Action.Builder(null, text, intent(context, action)).build()
    }
}

class FinderScreen(private val activity: MainActivity) {
    private val stay = Switch(activity).apply {
        text = "Stay connected in the background"
        textSize = 16f
        minHeight = activity.dp(48)
        setOnClickListener { stay(isChecked) }
    }

    val view = activity.column(
        activity.label("Find my phone", 20f),
        activity.label("The badge shows hot or cold as you walk around. It measures how strongly it hears your phone. Tap its screen to make the phone ring, even on silent."),
        activity.label("1. Put the finder on the badge", 16f).apply { setPadding(0, activity.dp(12), 0, 0) },
        activity.label("You need to do this once. Later, open FINDPHONE in the library on the badge.", 14f, QUIET),
        activity.button("Put the finder on the badge", main = true) { activity.addSketch("FindPhone") { } },
        activity.label("2. Let the badge reach this phone", 16f).apply { setPadding(0, activity.dp(12), 0, 0) },
        activity.label("Turn this on, or the badge can only find the phone while this app is open. It uses some battery on both. The app reconnects when the badge comes back into range.", 14f, QUIET),
        stay,
    ).apply { setPadding(0, activity.dp(8), 0, activity.dp(24)) }

    init {
        changed()
    }

    fun changed() {
        stay.isChecked = activity.session.stays
    }

    private fun stay(on: Boolean) {
        if (on && activity.session.state != Session.State.ON) {
            changed()
            return activity.error("Connect the badge first.")
        }
        activity.session.stays = on
        if (on) {
            FinderService.start(activity)
            activity.askForNotifications()
        } else {
            FinderService.stop(activity)
        }
    }
}
