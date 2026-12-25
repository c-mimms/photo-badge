package photobadge

/** One thing a sketch can use. example is what the app puts in a sketch. It is null for a tip. */
data class Entry(val title: String, val text: String, val example: String? = null)

data class Topic(val title: String, val entries: List<Entry>)

/** The help for sketches, and the names that the editor colours. */
object Reference {
    val topics = listOf(
        Topic("Start here", listOf(
            Entry("Two parts", "setup() runs once. Then loop() runs again and again until you leave the sketch.",
                "void setup() {\n  Screen.setTextSize(4);\n}\n\nvoid loop() {\n  delay(20);\n}\n"),
            Entry("Where things go", "The screen is round and 360 by 360 dots. x goes from left to right, y from top to bottom. The middle is 180, 180. The corners are cut off, so keep things within 180 dots of the middle."),
            Entry("When the picture appears", "Drawing is hidden until loop() ends, delay() starts, or you call Screen.show(). That keeps movement smooth."),
            Entry("Leave a sketch", "Press the middle and bottom buttons together on the badge. Your sketch stays in the library."),
            Entry("Run and save", "Your code saves while you type. Run sends it to the badge and starts it. Running it again replaces the old one."),
        )),
        Topic("Shapes", listOf(
            Entry("Screen.fillScreen(color)", "Paints the whole screen.", "Screen.fillScreen(COLOR_BLACK);"),
            Entry("Screen.fillCircle(x, y, r, color)", "A filled circle. x and y are its middle, r is its radius.", "Screen.fillCircle(180, 180, 60, COLOR_RED);"),
            Entry("Screen.drawCircle(x, y, r, color)", "The outline of a circle.", "Screen.drawCircle(180, 180, 60, COLOR_WHITE);"),
            Entry("Screen.fillRect(x, y, w, h, color)", "A filled box. x and y are its top left corner.", "Screen.fillRect(130, 130, 100, 100, COLOR_BLUE);"),
            Entry("Screen.drawRect(x, y, w, h, color)", "The outline of a box.", "Screen.drawRect(130, 130, 100, 100, COLOR_WHITE);"),
            Entry("Screen.fillRoundRect(x, y, w, h, r, color)", "A filled box with round corners of radius r.", "Screen.fillRoundRect(120, 150, 120, 60, 12, COLOR_GREEN);"),
            Entry("Screen.drawRoundRect(x, y, w, h, r, color)", "The outline of a box with round corners.", "Screen.drawRoundRect(120, 150, 120, 60, 12, COLOR_WHITE);"),
            Entry("Screen.fillTriangle(x0, y0, x1, y1, x2, y2, color)", "A filled triangle between three points.", "Screen.fillTriangle(180, 100, 110, 230, 250, 230, COLOR_YELLOW);"),
            Entry("Screen.drawTriangle(x0, y0, x1, y1, x2, y2, color)", "The outline of a triangle.", "Screen.drawTriangle(180, 100, 110, 230, 250, 230, COLOR_WHITE);"),
            Entry("Screen.drawLine(x0, y0, x1, y1, color)", "A line between two points.", "Screen.drawLine(80, 180, 280, 180, COLOR_CYAN);"),
            Entry("Screen.drawFastHLine(x, y, w, color)", "A level line, w dots long.", "Screen.drawFastHLine(80, 200, 200, COLOR_CYAN);"),
            Entry("Screen.drawFastVLine(x, y, h, color)", "An upright line, h dots long.", "Screen.drawFastVLine(180, 80, 200, COLOR_CYAN);"),
            Entry("Screen.drawPixel(x, y, color)", "One dot.", "Screen.drawPixel(180, 180, COLOR_WHITE);"),
            Entry("Screen.getPixel(x, y)", "The colour of one dot.", "uint16_t dot = Screen.getPixel(180, 180);"),
            Entry("Screen.drawBitmap(x, y, bits, w, h, color)", "A one-colour picture from your code. Each bit is a dot.",
                "static const uint8_t heart[] = {0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};\nScreen.drawBitmap(176, 176, heart, 8, 8, COLOR_RED);"),
            Entry("Screen.drawRGBBitmap(x, y, pixels, w, h)", "A colour picture from your code. Each number is the colour of a dot.",
                "static const uint16_t flag[] = {COLOR_RED, COLOR_WHITE, COLOR_BLUE};\nScreen.drawRGBBitmap(179, 180, flag, 3, 1);"),
            Entry("Screen.show()", "Shows your drawing now. You only need it inside a long loop without delay().", "Screen.show();"),
            Entry("Screen.brightness(level)", "The backlight, from 0 to 255. It goes back to normal after the sketch.", "Screen.brightness(128);"),
            Entry("Screen.width(), Screen.height()", "The size of the screen. Both are 360.", "int middle = Screen.width() / 2;"),
        )),
        Topic("Text on the screen", listOf(
            Entry("Screen.printCentered(text, y)", "Writes text in the middle, with its top at y.", "Screen.printCentered(\"Hello\", 164);"),
            Entry("Screen.setTextSize(size)", "A letter is 6 dots wide and 8 high, times the size. Size 4 fits about 12 letters across the middle.", "Screen.setTextSize(4);"),
            Entry("Screen.setTextColor(color)", "The colour of the next text.", "Screen.setTextColor(COLOR_YELLOW);"),
            Entry("Screen.setTextColor(color, background)", "Also paints behind the letters. Use it for a number that changes, so the old one disappears.", "Screen.setTextColor(COLOR_WHITE, COLOR_BLACK);"),
            Entry("Screen.setCursor(x, y)", "Where the next print() starts.", "Screen.setCursor(100, 180);"),
            Entry("Screen.print(value)", "Writes text or a number at the cursor.", "Screen.print(\"Hi\");"),
            Entry("Screen.println(value)", "The same, then goes to the left edge of the next line.", "Screen.println(42);"),
            Entry("Screen.setTextWrap(on)", "Turn it off to let long text run off the screen.", "Screen.setTextWrap(false);"),
            Entry("Screen.textWidth(text)", "How many dots wide the text will be.", "int wide = Screen.textWidth(\"Hello\");"),
            Entry("Screen.getCursorX(), Screen.getCursorY()", "Where the cursor is.", "int below = Screen.getCursorY() + 10;"),
        )),
        Topic("Colours", listOf(
            Entry("Ready-made colours", "COLOR_BLACK, COLOR_WHITE, COLOR_GRAY, COLOR_RED, COLOR_ORANGE, COLOR_YELLOW, COLOR_GREEN, COLOR_CYAN, COLOR_BLUE, COLOR_PURPLE, COLOR_PINK", "COLOR_ORANGE"),
            Entry("Screen.color565(red, green, blue)", "Mixes a colour. Each part goes from 0 to 255.", "uint16_t mixed = Screen.color565(255, 120, 0);"),
            Entry("256 colours at once", "One picture can hold 256 colours. After that, the badge uses the nearest one. fillScreen() starts a new set."),
        )),
        Topic("Touch and buttons", listOf(
            Entry("Screen.touched()", "True while a finger is on the screen.", "if (Screen.touched()) {\n  Screen.fillCircle(Screen.touchX(), Screen.touchY(), 10, COLOR_PINK);\n}"),
            Entry("Screen.touchX(), Screen.touchY()", "Where the finger is, or where it was last.", "int fingerX = Screen.touchX();\nint fingerY = Screen.touchY();"),
            Entry("digitalRead(button)", "HIGH while you press the button. The names are BUTTON_TOP, BUTTON_UP (the middle one) and BUTTON_DOWN (the bottom one).", "if (digitalRead(BUTTON_TOP) == HIGH) {\n  Screen.fillScreen(COLOR_BLACK);\n}"),
            Entry("pinMode(button, INPUT_PULLUP)", "Turns a button around: it then reads LOW while you press it. Many Arduino examples expect that.", "pinMode(BUTTON_TOP, INPUT_PULLUP);"),
            Entry("digitalWrite(LED_BUILTIN, HIGH)", "The badge has no light, so this shows a dot near the bottom of the screen.", "digitalWrite(LED_BUILTIN, HIGH);"),
        )),
        Topic("Time", listOf(
            Entry("delay(ms)", "Shows the picture, then waits. 1000 is one second.", "delay(20);"),
            Entry("millis()", "Milliseconds since the badge started. Use it to do things at set times without waiting.",
                "static unsigned long last = 0;\nif (millis() - last >= 1000) {\n  last = millis();\n}"),
            Entry("micros()", "The same in millionths of a second.", "unsigned long started = micros();"),
            Entry("delayMicroseconds(us)", "A very short wait. It does not show the picture.", "delayMicroseconds(100);"),
            Entry("yield()", "Lets the badge do its own work. Call it inside a long loop, or the badge cannot answer the app.", "yield();"),
        )),
        Topic("Numbers", listOf(
            Entry("random(high)", "A random whole number from 0 up to high - 1.", "int dice = random(6) + 1;"),
            Entry("random(low, high)", "A random whole number from low up to high - 1.", "int spot = random(60, 300);"),
            Entry("randomSeed(micros())", "Put this in setup(), or random() gives the same numbers each time.", "randomSeed(micros());"),
            Entry("map(value, fromLow, fromHigh, toLow, toHigh)", "Moves a number from one range to another.", "int level = map(Screen.touchX(), 0, 359, 0, 255);"),
            Entry("constrain(value, low, high)", "Keeps a number between two others.", "int kept = constrain(400, 0, 359);"),
            Entry("min(a, b), max(a, b), abs(a)", "The smaller one, the larger one, and the number without its minus sign.", "int larger = max(3, 8);"),
            Entry("sin(angle), cos(angle)", "For circles and waves. Angles are in radians: a full turn is TWO_PI. radians(90) turns degrees into radians.",
                "float angle = millis() / 1000.0;\nint ballX = 180 + cos(angle) * 120;\nint ballY = 180 + sin(angle) * 120;"),
            Entry("sqrt(a), pow(a, b), sq(a)", "Square root, a to the power of b, and a times a.", "float distance = sqrt(sq(30.0) + sq(40.0));"),
            Entry("round(a), floor(a), ceil(a)", "To the nearest whole number, down, and up.", "int whole = round(2.6);"),
            Entry("atan2(y, x), degrees(a)", "The angle of a point as seen from 0, 0, and radians into degrees.", "float pointing = degrees(atan2(30, 40));"),
            Entry("bitRead(value, bit), bitWrite(value, bit, on)", "Reads or sets one bit. bitSet() and bitClear() do it without on. lowByte() and highByte() take a number apart.",
                "byte flags = 0;\nbitWrite(flags, 3, 1);"),
        )),
        Topic("Text in variables", listOf(
            Entry("String", "Text that can grow. Join pieces with +.", "String words = String(\"Count: \") + 7;"),
            Entry("text.length()", "How many letters it has.", "int letters = String(\"badge\").length();"),
            Entry("text.substring(from, to)", "A piece of the text. The letter at to is not included.", "String piece = String(\"badge\").substring(0, 3);"),
            Entry("text.indexOf(what)", "Where something starts, or -1 if it is not there.", "int found = String(\"badge\").indexOf(\"dg\");"),
            Entry("text.toInt(), text.toFloat()", "Turns text into a number.", "int number = String(\"42\").toInt();"),
            Entry("text.trim(), text.toUpperCase()", "trim() removes spaces at both ends. toUpperCase() and toLowerCase() change the letters. All of them change the text itself.",
                "String shout = \" hi \";\nshout.trim();\nshout.toUpperCase();"),
        )),
        Topic("Talk to the app", listOf(
            Entry("Serial.println(value)", "Writes a line below your code in this app, and to the USB port. Use it to find out what your sketch does.", "Serial.println(\"Here\");"),
            Entry("Serial.print(value)", "The same without a new line.", "Serial.print(millis());"),
            Entry("printf(format, ...)", "Writes several values at once. %d is a whole number, %.2f a number with two decimals, %s text.", "printf(\"x %d, y %d\\n\", Screen.touchX(), Screen.touchY());"),
            Entry("Serial.available()", "How many letters you have typed that the sketch has not read yet.", "if (Serial.available()) {\n  String line = Serial.readStringUntil('\\n');\n  line.trim();\n  Serial.println(line);\n}"),
            Entry("Serial.readStringUntil('\\n')", "Reads one line that you typed.", "String typed = Serial.readStringUntil('\\n');"),
            Entry("Serial.read(), Serial.parseInt()", "Reads one letter, or a whole number.", "int asked = Serial.parseInt();"),
            Entry("Serial.begin(speed)", "Not needed on the badge. It is here so that other sketches work.", "Serial.begin(115200);"),
        )),
        Topic("Tips and limits", listOf(
            Entry("Make it faster", "Drawing the whole screen again takes about 25 milliseconds, so 40 pictures a second at most. Changing a small part is much faster."),
            Entry("Size", "A sketch and its fixed variables can use 48 KB. An empty one takes about 5 KB. malloc() can use about 75 KB more."),
            Entry("What the badge does not have", "No speaker, no microphone for sketches, no spare pins. So tone(), analogRead() and analogWrite() do not work. Libraries that need Wi-Fi, Bluetooth or a certain chip do not work either."),
            Entry("Find a mistake", "The app shows the line with the mistake. If that line looks right, check the one above it for a missing ; or }."),
            Entry("If a sketch hangs", "A loop that never ends, and never calls delay() or yield(), stops the badge from answering. The badge restarts by itself."),
        )),
    )

    private val constants = setOf(
        "HIGH", "LOW", "INPUT", "OUTPUT", "INPUT_PULLUP", "BUTTON_UP", "BUTTON_DOWN", "BUTTON_TOP", "LED_BUILTIN",
        "PI", "HALF_PI", "TWO_PI", "Screen", "Serial", "setup", "loop",
    )
    private val names = topics.flatMap { it.entries }
        .flatMap { Regex("""\w+(?=\()""").findAll(it.title + " " + it.text).map(MatchResult::value) }.toSet() + constants

    fun knows(word: String) = word in names || word.startsWith("COLOR_")

    fun search(what: String): List<Topic> {
        val words = what.trim().split(Regex("""\s+"""))
        return topics.mapNotNull { topic ->
            val found = topic.entries.filter { entry -> words.all { "${topic.title} ${entry.title} ${entry.text}".contains(it, ignoreCase = true) } }
            if (found.isEmpty()) null else topic.copy(entries = found)
        }
    }
}
