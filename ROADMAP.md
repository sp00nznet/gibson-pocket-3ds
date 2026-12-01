# Roadmap

## Next (in this order, from the brief)
1. **Keys on the console:** generate an RSA key on the 3DS with a progress screen (RSA-3072 takes tens of
   seconds) and show the public key as text and a QR code.
2. **NYX chat:** an optional plain-HTTP host setting (Ollama or llama.cpp on the LAN, e.g. a local model with qwen3-coder),
   one JSON POST through the 3DS HTTP service, and the last screen of output sent when you ask. No API keys on
   the SD card, ever.
3. **The toys:** dial 555-0199 (a BBS with one door game), scan, nfo, and the rm -rf red alert (theater only, flashes
   at most 2.5 a second).

## Hardware (needs a New 2DS XL)
- The lid-shut test: does the link stay up, do the backlights go off and come back, and what does it cost in battery?
- HOME suspends the app and may drop the socket. Detect that and reconnect, or say so.
- The QA journey: Wi-Fi dropping in the middle of vim, a wrong password, a host that doesn't answer, and fast typing
  on the touch keyboard.

## Later
- Retry the password without dialing again, and keyboard-interactive auth.
- Scrollback search. Copying a screen region.
- Redraw only the rows that changed, for battery.
- Old 3DS tuning.
- Drop the city alpha to 0.30 while the alternate screen is up (htop, vim, less): the art director's flagged number.
- newlib: paste COPYING.NEWLIB into THIRD_PARTY.md before any copy goes outside the two devs (legal, 2026-12-01).
