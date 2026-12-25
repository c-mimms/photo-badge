package photobadge

enum class Part { COMMENT, TEXT, NUMBER, WORD, BUILT_IN, COMMAND }

data class Piece(val start: Int, val end: Int, val part: Part)

/** Finds the parts of a sketch that the editor colours. */
object Colouring {
    private val PIECE = Regex(
        """(//[^\n]*+|/\*(?:[^*]|\*(?!/))*+(?:\*/)?)""" +
            """|("(?:\\.|[^"\\\n])*+"?|'(?:\\.|[^'\\\n])*+'?)""" +
            """|(?m:^)[ \t]*+(#[ \t]*+\w+)""" +
            """|\b(0[xX][0-9a-fA-F]++\w*+|0[bB][01]++|\d[\d.]*+(?:[eE][+-]?+\d++)?\w*+)""" +
            """|([A-Za-z_]\w*+)""",
    )
    private val WORDS = (
        "if else for while do switch case default break continue return goto new delete this sizeof true false nullptr NULL " +
            "void bool boolean char byte word short int long float double unsigned signed const constexpr static volatile extern inline auto " +
            "struct class enum union public private protected virtual override template typename typedef using namespace operator " +
            "int8_t int16_t int32_t int64_t uint8_t uint16_t uint32_t uint64_t size_t String"
        ).split(" ").toSet()

    fun pieces(text: CharSequence): List<Piece> {
        val found = mutableListOf<Piece>()
        for (match in PIECE.findAll(text)) {
            val group = (1..5).first { match.groups[it] != null }
            val word = match.groups[group]!!
            val part = when (group) {
                1 -> Part.COMMENT
                2 -> Part.TEXT
                3 -> Part.COMMAND
                4 -> Part.NUMBER
                else -> if (word.value in WORDS) Part.WORD else if (Reference.knows(word.value)) Part.BUILT_IN else continue
            }
            val start = match.range.first + match.value.indexOf(word.value)
            found += Piece(start, start + word.value.length, part)
        }
        return found
    }
}
