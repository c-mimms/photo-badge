package photobadge

/** One message from the compiler. The line is 0 when the message is not about a line of the sketch. */
data class Problem(val line: Int, val text: String)

/** Does what the Arduino IDE does to a sketch before and after it compiles. */
object Sketch {
    private val FUNCTION = Regex("""^[\w\s:<>,*&\[\]]*?[\w>][\s*&]+(\w+)\s*\([^{}=]*\)\s*$""")
    private val NOT_TYPES = setOf("template", "typedef", "using", "namespace", "else", "return")
    private val COMPILER = Regex("""^(.+?):(\d+):\d+: (?:fatal )?error: (.*)$""")
    private val LINKER = Regex("""^\S*lld\S*: error: (.*)$""")
    private val USED_BY = Regex("""^>>> referenced by .*?\.ino:(\d+).*$""")

    /** Adds the Arduino header, and declares each function that the sketch uses above its definition. */
    fun toCpp(file: String, text: String): String {
        val plain = blank(text)
        val functions = functions(plain)
        val early = functions.filter { (name, at, _) -> Regex("""\b$name\b""").containsMatchIn(plain.substring(0, at)) }
        val start = "#include <Arduino.h>\n#line 1 \"$file\"\n"
        if (early.isEmpty()) return start + text + "\n"
        val at = functions.first().start
        val line = text.substring(0, at).count { it == '\n' } + 1
        val declarations = early.joinToString("\n") { it.head.replace(Regex("""\s+"""), " ").trim() + ";" }
        return start + text.substring(0, at) + "\n" + declarations + "\n#line $line \"$file\"\n" + text.substring(at) + "\n"
    }

    fun problems(file: String, output: String): List<Problem> {
        val found = mutableListOf<Problem>()
        for (line in output.lines()) {
            COMPILER.find(line)?.let {
                val (where, number, what) = it.destructured
                found += if (where == file) Problem(number.toInt(), what) else Problem(0, "${where.substringAfterLast('/')}: $what")
                return@let
            } ?: LINKER.find(line)?.let {
                found += Problem(0, it.groupValues[1].replace("undefined symbol: ", "Nothing defines "))
            } ?: USED_BY.find(line)?.let {
                val last = found.lastOrNull()
                if (last != null && last.line == 0) found[found.lastIndex] = last.copy(line = it.groupValues[1].toInt())
            }
        }
        return found
    }

    private data class Function(val name: String, val start: Int, val head: String)

    private fun functions(plain: String): List<Function> {
        val found = mutableListOf<Function>()
        var start = 0
        var depth = 0
        var brackets = 0
        for ((i, c) in plain.withIndex()) when (c) {
            '(' -> brackets++
            ')' -> brackets--
            ';' -> if (depth == 0 && brackets == 0) start = i + 1
            '{' -> {
                if (depth == 0 && brackets == 0) {
                    val head = plain.substring(start, i)
                    val first = Regex("""\w+""").find(head)?.value
                    val name = FUNCTION.find(head)?.groupValues?.get(1)
                    if (name != null && first !in NOT_TYPES) {
                        found += Function(name, start + head.length - head.trimStart().length, head)
                    }
                }
                depth++
            }
            '}' -> {
                depth--
                if (depth == 0) start = i + 1
            }
        }
        return found
    }

    /** Replaces comments, text in quotes and lines that start with # by spaces. Every position stays the same. */
    private fun blank(text: String): String {
        val out = StringBuilder(text)
        var i = 0
        var lineStart = true

        fun wipe(end: Int) {
            val stop = minOf(end, text.length)
            while (i < stop) {
                if (text[i] != '\n') out[i] = ' '
                i++
            }
        }

        fun find(what: String, from: Int) = text.indexOf(what, from).let { if (it < 0) text.length else it }

        fun lineEnd(): Int {
            var end = find("\n", i)
            while (end < text.length && text.substring(i, end).trimEnd('\r').endsWith('\\')) end = find("\n", end + 1)
            return end
        }

        fun quoteEnd(quote: Char): Int {
            var end = i + 1
            while (end < text.length && text[end] != quote && text[end] != '\n') end += if (text[end] == '\\') 2 else 1
            return end + 1
        }

        while (i < text.length) {
            val c = text[i]
            when {
                text.startsWith("//", i) -> wipe(lineEnd())
                text.startsWith("/*", i) -> wipe(find("*/", i + 2) + 2)
                c == '#' && lineStart -> wipe(lineEnd())
                text.startsWith("R\"", i) -> {
                    val open = find("(", i)
                    wipe(find(")" + text.substring(minOf(i + 2, open), open) + "\"", open) + open - i)
                }
                c == '"' -> wipe(quoteEnd('"'))
                c == '\'' && !(i > 0 && text.substring(0, i).takeLastWhile { it.isLetterOrDigit() }.firstOrNull()?.isDigit() == true) -> wipe(quoteEnd('\''))
                else -> {
                    if (c == '\n') lineStart = true else if (!c.isWhitespace()) lineStart = false
                    i++
                }
            }
        }
        return out.toString()
    }
}
