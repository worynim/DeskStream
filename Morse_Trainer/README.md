**English** | [한국어](README.ko.md)

# Morse_Trainer — Morse code practice key

Press one DeskStream screen like a telegraph key to send Morse code. The buzzer sounds while the key is down
(sidetone) and the dots and dashes are decoded into letters on the screens. Practice mode shows a letter, words mode shows a word, and each grades what you send.

- **AUTO** speed: recent press lengths are split into a short group (dots) and a long group (dashes), so the keyer learns your speed. One dot and one dash are enough to lock on. Fixed speed (5–40 WPM) is also available.
- A letter ends after 2.5 dot lengths of silence, a word space after 5 (a little looser than the textbook 3 and 7).
- Eight or more dots in a row is the error prosign — it deletes one letter.
- Practice uses the first n letters (level) of the **Koch order** (`KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X`). Letters you miss come up more often.
- AUTO LV (on by default): when you get at least 90% (18) of your last 20 answers right at the current level, the level goes up by one and the new letter comes up as the next question. Screen 2 briefly shows `LEVEL UP! +letter`; with sound on you hear a rising chime and then the new letter's code.
- **WORDS**: a word appears and you send it letter by letter. Each right letter turns inverted and you move on; a wrong one shows an X under that spot with the right code, and you send the same letter again (the word counts as missed). After the last letter the next word comes up.
  WORD LV: 1 = easy 2–3 letter words, 2 = 4 letters, 3 = 5 letters, 4 = 6–7 letters, 5 = ham abbreviations and Q codes (CQ, DE, QTH, 73 …). With AUTO LV on, WORD LV goes up by one when at least 8 of your last 10 words were sent without a mistake.
- The digit 0 is drawn as a slashed zero (like Ø) so it is not confused with the letter O (question letter, words, decoded text, level letter list).
- OLED contrast is kept low (10) to reduce burn-in. With no key or button press for 5 minutes the screens turn off — the first press after that only wakes them, silently.

## Screens (right hand, default)

| Screen | Content |
|:--|:--|
| 1 | FREE: decoded text (first half) · PRACTICE: question letter (+ code hint) · WORDS: the word (sent letters inverted, next letter underlined, + code hint) · SETUP: item list |
| 2 | FREE: decoded text (second half) · PRACTICE: score, streak, level, right answers out of the last 20 (`LAST20 n/20`) · WORDS: word score, streak, WORD LV, last 10 words (`LAST10 n/10`) · SETUP: item help |
| 3 | Dots and dashes being sent, the likely letter, a press-length bar (tick = dot/dash boundary), speed · SETUP: value |
| 4 | **Key** — the screen inverts while pressed so you can see it around your finger |

Set HAND to LEFT to mirror the layout (screen 1 becomes the key). The band at the bottom of screens 1–3 names that button's role.

## Controls

| Button | FREE | PRACTICE | WORDS | SETUP |
|:--|:--|:--|:--|:--|
| Screen 4 (key) | send | send | send | next item |
| Screen 3 | play back the text | play the question | play the word | + (repeats while held) |
| Screen 2 | delete a letter · hold = clear all | skip | skip | − (repeats while held) |
| Screen 1 | next mode | next mode | next mode | next mode |

Mode order: FREE → PRACTICE → WORDS → SETUP.

To open the launcher: unplug USB, then plug it back in (or reset) while holding BTN1, and keep holding BTN1 for 2 more seconds (the app itself never jumps to the launcher).

Settings: SPEED (AUTO / 5–40 WPM) · TONE (400–1200 Hz) · SOUND · LEVEL (2–41) · AUTO LV (raise the level automatically, letters and words) · WORD LV (word difficulty 1–5) · HINT (show the code above the question) · HAND.
Settings and the speed AUTO learned are saved in NVS `morse`.

## Files

| File | Content |
|:--|:--|
| `Morse_Trainer.ino` | key reading (1 ms task), input, drawing, sound, storage |
| `keyer.h/.cpp` | dot/dash/letter/space decisions, adaptive speed (pure C++) |
| `morse_code.h/.cpp` | international Morse table, text → tone list |
| `practice.h/.cpp` | question picking and grading (Koch order, weights, auto level-up check) |
| `word_list.h/.cpp` | word lists (5 difficulty levels) |
| `word_practice.h/.cpp` | word picking, per-letter grading, auto level-up check (pure C++) |
| `text_log.h/.cpp` | decoded text buffer and line wrapping |
| `config.h` | speed, timing, sound and practice constants |
| `test/` | host tests (`bash test/run_all.sh`) |

## Install and build

Flash it from the [web flasher](https://worynim.github.io/DeskStream/) (number 21) or install it from the launcher list on the device. To build it yourself:

- Libraries: DeskStreamCore (`bash scripts/link-arduino-lib.sh`), U8g2
- Board: `esp32:esp32:makergo_c3_supermini`, CPU 160 MHz, default partition

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Morse_Trainer
```

Serial (115200) prints `C <letter> <code> dot <ms> dash <ms> thr <ms> wpm <n>` for each letter — useful when tuning the thresholds.
