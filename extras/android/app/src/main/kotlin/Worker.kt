package photobadge.app

import android.os.Handler
import android.os.Looper
import android.util.Log
import java.util.concurrent.PriorityBlockingQueue
import java.util.concurrent.atomic.AtomicLong
import kotlin.concurrent.thread

/** One thread talks to the badge. What the person asks for goes before background work. */
class Worker {
    private class Task(val background: Boolean, val order: Long, val work: () -> Unit) : Comparable<Task> {
        override fun compareTo(other: Task) = compareValuesBy(this, other, { it.background }, { it.order })
    }

    private val queue = PriorityBlockingQueue<Task>()
    private val order = AtomicLong()
    private val main = Handler(Looper.getMainLooper())

    init {
        thread(name = "badge") {
            while (true) {
                try {
                    queue.take().work()
                } catch (e: Exception) {
                    Log.e(TAG, "task failed", e)
                }
            }
        }
    }

    fun post(background: Boolean = false, work: () -> Unit) {
        queue.put(Task(background, order.getAndIncrement(), work))
    }

    fun ui(delayMs: Long = 0, work: () -> Unit) {
        main.postDelayed(work, delayMs)
    }

    fun dropBackground() {
        queue.removeIf { it.background }
    }
}
