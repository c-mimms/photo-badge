package photobadge

/** One thing a sketch can use. example is what the app puts in a sketch. It is null for a tip. */
data class Entry(val title: String, val text: String, val example: String? = null)

data class Topic(val title: String, val entries: List<Entry>)

/** The help for sketches, and the names that the editor colours. */
object Reference {
    val topics = listOf(
        Topic("Start here", listOf(
            Entry("The two parts of a sketch", "The badge runs setup() once, when the sketch starts. Then it runs loop() over and over until you leave the sketch.",
                "void setup() {\n  Screen.setTextSize(4);\n}\n\nvoid loop() {\n  delay(20);\n}\n"),
            Entry("Screen positions", "The screen is 360 dots wide and 360 dots high. x counts from the left and y counts from the top, so the center is 180, 180. The screen is round, so anything in the corners is hidden."),
            Entry("When your drawing appears", "The badge draws in the background, then shows the finished picture. It does this at the end of loop(), at each delay(), and when you call Screen.show()."),
            Entry("Leave a sketch", "Press the middle and bottom buttons on the badge at the same time. The sketch stays in the badge library, so you can open it again."),
            Entry("Run a sketch", "Tap Run to send the sketch to the badge and start it. If the badge already has a sketch with the same name, the new one replaces it. The app saves your code as you type."),
        )),
        Topic("Shapes", listOf(
            Entry("Screen.fillScreen(color)", "Fills the whole screen with one color. Use it at the start of loop() to clear the last picture.", "Screen.fillScreen(COLOR_BLACK);"),
            Entry("Screen.fillCircle(x, y, r, color)", "Draws a solid circle. x, y is the center and r is the radius.", "Screen.fillCircle(180, 180, 60, COLOR_RED);"),
            Entry("Screen.drawCircle(x, y, r, color)", "Draws the outline of a circle. x, y is the center and r is the radius.", "Screen.drawCircle(180, 180, 60, COLOR_WHITE);"),
            Entry("Screen.fillRect(x, y, w, h, color)", "Draws a solid rectangle. x, y is the top left corner, w is the width and h is the height.", "Screen.fillRect(130, 130, 100, 100, COLOR_BLUE);"),
            Entry("Screen.drawRect(x, y, w, h, color)", "Draws the outline of a rectangle. x, y is the top left corner, w is the width and h is the height.", "Screen.drawRect(130, 130, 100, 100, COLOR_WHITE);"),
            Entry("Screen.fillRoundRect(x, y, w, h, r, color)", "Draws a solid rectangle with rounded corners. r sets how round the corners are.", "Screen.fillRoundRect(120, 150, 120, 60, 12, COLOR_GREEN);"),
            Entry("Screen.drawRoundRect(x, y, w, h, r, color)", "Draws the outline of a rectangle with rounded corners. r sets how round the corners are.", "Screen.drawRoundRect(120, 150, 120, 60, 12, COLOR_WHITE);"),
            Entry("Screen.fillTriangle(x0, y0, x1, y1, x2, y2, color)", "Draws a solid triangle. Give the x and y of each of its three corners.", "Screen.fillTriangle(180, 100, 110, 230, 250, 230, COLOR_YELLOW);"),
            Entry("Screen.drawTriangle(x0, y0, x1, y1, x2, y2, color)", "Draws the outline of a triangle. Give the x and y of each of its three corners.", "Screen.drawTriangle(180, 100, 110, 230, 250, 230, COLOR_WHITE);"),
            Entry("Screen.drawLine(x0, y0, x1, y1, color)", "Draws a straight line from x0, y0 to x1, y1.", "Screen.drawLine(80, 180, 280, 180, COLOR_CYAN);"),
            Entry("Screen.drawFastHLine(x, y, w, color)", "Draws a horizontal line. It starts at x, y and goes right for w dots.", "Screen.drawFastHLine(80, 200, 200, COLOR_CYAN);"),
            Entry("Screen.drawFastVLine(x, y, h, color)", "Draws a vertical line. It starts at x, y and goes down for h dots.", "Screen.drawFastVLine(180, 80, 200, COLOR_CYAN);"),
            Entry("Screen.drawPixel(x, y, color)", "Colors one dot (pixel).", "Screen.drawPixel(180, 180, COLOR_WHITE);"),
            Entry("Screen.getPixel(x, y)", "Returns the color of the dot (pixel) at x, y.", "uint16_t dot = Screen.getPixel(180, 180);"),
            Entry("Screen.drawBitmap(x, y, bits, w, h, color)", "Draws a small picture in one color, from data in your code. Each bit is one dot: 1 is drawn and 0 is left alone. The example is a heart, 8 dots wide.",
                "static const uint8_t heart[] = {0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};\nScreen.drawBitmap(176, 176, heart, 8, 8, COLOR_RED);"),
            Entry("Screen.drawRGBBitmap(x, y, pixels, w, h)", "Draws a small picture in many colors, from data in your code. List one color for each dot, row by row from the top left.",
                "static const uint16_t flag[] = {COLOR_RED, COLOR_WHITE, COLOR_BLUE};\nScreen.drawRGBBitmap(179, 180, flag, 3, 1);"),
            Entry("Screen.show()", "Shows what you have drawn so far. You need it only in a long loop that has no delay().", "Screen.show();"),
            Entry("Screen.brightness(level)", "Sets how bright the screen is, from 0 (darkest) to 255 (brightest). The badge returns to its own setting when you leave the sketch.", "Screen.brightness(128);"),
            Entry("Screen.width(), Screen.height()", "Return the width and height of the screen. Both are 360.", "int middle = Screen.width() / 2;"),
        )),
        Topic("Writing on the screen", listOf(
            Entry("Screen.printCentered(text, y)", "Writes text centered from left to right. y is the top of the text.", "Screen.printCentered(\"Hello\", 164);"),
            Entry("Screen.setTextSize(size)", "Sets the text size. At size 1, each letter takes 6 by 8 dots. At size 4, each letter takes 24 by 32 dots, and about 12 letters fit across the middle of the screen.", "Screen.setTextSize(4);"),
            Entry("Screen.setTextColor(color)", "Sets the color for the text you write next.", "Screen.setTextColor(COLOR_YELLOW);"),
            Entry("Screen.setTextColor(color, background)", "Sets the text color and the color behind it. Use it for numbers that change: the new number covers the old one.", "Screen.setTextColor(COLOR_WHITE, COLOR_BLACK);"),
            Entry("Screen.setCursor(x, y)", "Sets where the next Screen.print() starts. x, y is the top left corner of the first letter.", "Screen.setCursor(100, 180);"),
            Entry("Screen.print(value)", "Writes text or a number at the cursor, then moves the cursor to the end of it.", "Screen.print(\"Hi\");"),
            Entry("Screen.println(value)", "Writes text or a number, then moves the cursor to the start of the next line. Lines start at the left edge, which the round screen hides except near the middle.", "Screen.println(42);"),
            Entry("Screen.setTextWrap(on)", "Chooses what happens to text that is too wide. true continues it on the next line, which is the normal setting. false lets it run off the screen.", "Screen.setTextWrap(false);"),
            Entry("Screen.textWidth(text)", "Returns the width of the text in dots, at the current text size.", "int wide = Screen.textWidth(\"Hello\");"),
            Entry("Screen.getCursorX(), Screen.getCursorY()", "Return the position of the cursor.", "int below = Screen.getCursorY() + 10;"),
        )),
        Topic("Colors", listOf(
            Entry("Ready-made colors", "COLOR_BLACK, COLOR_WHITE, COLOR_GRAY, COLOR_RED, COLOR_ORANGE, COLOR_YELLOW, COLOR_GREEN, COLOR_CYAN, COLOR_BLUE, COLOR_PURPLE, COLOR_PINK", "COLOR_ORANGE"),
            Entry("Screen.color565(red, green, blue)", "Mixes your own color from red, green and blue. Each amount goes from 0 (none) to 255 (full).", "uint16_t mixed = Screen.color565(255, 120, 0);"),
            Entry("Limit of 256 colors", "The screen can hold 256 different colors at a time. If you use more, the badge picks the closest color it already has. Screen.fillScreen() resets the count."),
        )),
        Topic("Touch and buttons", listOf(
            Entry("Screen.touched()", "Returns true while a finger is on the screen.", "if (Screen.touched()) {\n  Screen.fillCircle(Screen.touchX(), Screen.touchY(), 10, COLOR_PINK);\n}"),
            Entry("Screen.touchX(), Screen.touchY()", "Return the position of the finger. After the finger lifts, they return the last position.", "int fingerX = Screen.touchX();\nint fingerY = Screen.touchY();"),
            Entry("digitalRead(button)", "Returns HIGH while you hold the button down, and LOW when you do not. The buttons are BUTTON_TOP, BUTTON_UP (the middle one) and BUTTON_DOWN (the bottom one).", "if (digitalRead(BUTTON_TOP) == HIGH) {\n  Screen.fillScreen(COLOR_BLACK);\n}"),
            Entry("pinMode(button, INPUT_PULLUP)", "Swaps the button readings, so digitalRead() returns LOW while you hold the button down. Add it when you copy an Arduino example that expects this.", "pinMode(BUTTON_TOP, INPUT_PULLUP);"),
            Entry("digitalWrite(LED_BUILTIN, HIGH)", "Turns the built-in light on. Use LOW to turn it off. The badge has no light, so an orange dot near the bottom of the screen takes its place.", "digitalWrite(LED_BUILTIN, HIGH);"),
        )),
        Topic("Time", listOf(
            Entry("delay(ms)", "Shows your drawing, then waits. The time is in milliseconds: 1000 is one second.", "delay(20);"),
            Entry("millis()", "Returns the time since the badge started, in milliseconds. Use it to do something on a schedule while the rest of the sketch keeps running. The example does something once a second.",
                "static unsigned long last = 0;\nif (millis() - last >= 1000) {\n  last = millis();\n}"),
            Entry("micros()", "Returns the time since the badge started, in microseconds. There are 1,000,000 in a second.", "unsigned long started = micros();"),
            Entry("delayMicroseconds(us)", "Waits for a very short time, in microseconds. Unlike delay(), it does not show your drawing.", "delayMicroseconds(100);"),
            Entry("yield()", "Gives the badge a moment to talk to the app and check its buttons. Call it inside any long loop that has no delay().", "yield();"),
        )),
        Topic("Numbers and math", listOf(
            Entry("random(high)", "Returns a random whole number from 0 up to, but not including, high. The example rolls a die: 1 to 6.", "int dice = random(6) + 1;"),
            Entry("random(low, high)", "Returns a random whole number from low up to, but not including, high.", "int spot = random(60, 300);"),
            Entry("randomSeed(micros())", "Makes random() give different numbers each time you run the sketch. Call it once, in setup().", "randomSeed(micros());"),
            Entry("map(value, fromLow, fromHigh, toLow, toHigh)", "Converts a number from one range to another. The example turns a finger position (0 to 359) into a brightness (0 to 255).", "int level = map(Screen.touchX(), 0, 359, 0, 255);"),
            Entry("constrain(value, low, high)", "Keeps a number within limits. Below low it returns low, and above high it returns high.", "int kept = constrain(400, 0, 359);"),
            Entry("min(a, b), max(a, b), abs(a)", "min() returns the smaller number and max() returns the larger one. abs() removes the minus sign.", "int larger = max(3, 8);"),
            Entry("sin(angle), cos(angle)", "Use these to move things in circles and waves. Angles are in radians, and a full circle is TWO_PI. radians(90) converts 90 degrees. The example finds a point that circles the center.",
                "float angle = millis() / 1000.0;\nint ballX = 180 + cos(angle) * 120;\nint ballY = 180 + sin(angle) * 120;"),
            Entry("sqrt(a), pow(a, b), sq(a)", "sqrt() returns the square root. pow(a, b) returns a to the power of b. sq(a) returns a times a. The example finds the distance between two points that are 30 dots apart across and 40 dots apart down.", "float distance = sqrt(sq(30.0) + sq(40.0));"),
            Entry("round(a), floor(a), ceil(a)", "round() goes to the nearest whole number, floor() goes down and ceil() goes up.", "int whole = round(2.6);"),
            Entry("atan2(y, x), degrees(a)", "atan2() returns the direction from 0, 0 to the point x, y, in radians. degrees() converts radians to degrees.", "float pointing = degrees(atan2(30, 40));"),
            Entry("bitRead(value, bit), bitWrite(value, bit, on)", "bitRead() returns one bit of a number, and bitWrite() changes one. Bit 0 is the lowest. bitSet() makes a bit 1 and bitClear() makes it 0. lowByte() and highByte() return the lowest 8 bits and the 8 bits above them.",
                "byte flags = 0;\nbitWrite(flags, 3, 1);"),
        )),
        Topic("Working with text", listOf(
            Entry("String", "Holds text. Use + to join text and numbers.", "String words = String(\"Count: \") + 7;"),
            Entry("text.length()", "Returns the number of characters in the text.", "int letters = String(\"badge\").length();"),
            Entry("text.substring(from, to)", "Returns part of the text. Counting starts at 0, and the character at to is left out. The example gives \"bad\".", "String piece = String(\"badge\").substring(0, 3);"),
            Entry("text.indexOf(what)", "Returns the position where what first appears in the text, counting from 0. Returns -1 if it does not appear.", "int found = String(\"badge\").indexOf(\"dg\");"),
            Entry("text.toInt(), text.toFloat()", "Turn text into a number. toInt() gives a whole number and toFloat() keeps the decimals.", "int number = String(\"42\").toInt();"),
            Entry("text.trim(), text.toUpperCase()", "trim() removes spaces from both ends. toUpperCase() and toLowerCase() change the letters. These change the text itself, so you do not need to store a result.",
                "String shout = \" hi \";\nshout.trim();\nshout.toUpperCase();"),
        )),
        Topic("Messages to and from the app", listOf(
            Entry("Serial.println(value)", "Sends a line of text to the app, which shows it below your code. Use it to check what your sketch is doing. A computer on the USB port gets it too.", "Serial.println(\"Here\");"),
            Entry("Serial.print(value)", "Sends text to the app without starting a new line after it.", "Serial.print(millis());"),
            Entry("printf(format, ...)", "Sends a line with several values in it. Use %d for a whole number, %.2f for a number with two decimals and %s for text. End the line with \\n.", "printf(\"x %d, y %d\\n\", Screen.touchX(), Screen.touchY());"),
            Entry("Serial.available()", "Returns how many typed characters are waiting to be read. The example reads a line that you type in the app and sends it back.", "if (Serial.available()) {\n  String line = Serial.readStringUntil('\\n');\n  line.trim();\n  Serial.println(line);\n}"),
            Entry("Serial.readStringUntil('\\n')", "Reads what you typed, up to the end of the line. If nothing arrives, it gives up after one second.", "String typed = Serial.readStringUntil('\\n');"),
            Entry("Serial.read(), Serial.parseInt()", "Serial.read() reads one character. Serial.parseInt() reads a whole number.", "int asked = Serial.parseInt();"),
            Entry("Serial.begin(speed)", "The badge does not need this. It is allowed so that sketches written for other boards still work.", "Serial.begin(115200);"),
        )),
        Topic("Tips and limits", listOf(
            Entry("Make a sketch faster", "Redrawing the whole screen takes about 25 milliseconds, so the limit is about 40 pictures a second. To go faster, redraw only the part that changed."),
            Entry("Memory limits", "A sketch and its global variables can use up to 48 KB together. An empty sketch uses about 5 KB. You can get about 75 KB more with malloc()."),
            Entry("What does not work", "The badge has no working speaker, and sketches cannot use its microphone. It has no spare pins, so tone(), analogRead() and analogWrite() do not work. Neither do libraries for Wi-Fi, Bluetooth or a specific chip."),
            Entry("Fix an error", "The app marks the line where the error showed up. If that line looks right, check the line above it for a missing ; or }."),
            Entry("If the badge freezes", "A loop that never ends and never calls delay() or yield() freezes the badge. The badge restarts by itself after about 16 seconds."),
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
