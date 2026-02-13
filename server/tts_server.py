"""
Local TTS proxy server for AquaRadio.
Receives text from the ESP32 over plain HTTP, calls OpenAI TTS API,
and streams back raw MP3 bytes.

Usage:
    pip install flask openai
    python tts_server.py

ESP32 calls:  GET http://<your-ip>:5123/tts?text=Hello+world
Server returns: MP3 audio bytes (Content-Type: audio/mpeg)
"""

import os
import io
from dotenv import load_dotenv
from flask import Flask, request, Response
from openai import OpenAI
from pydub import AudioSegment

load_dotenv()

app = Flask(__name__)

client = OpenAI(api_key=os.environ.get("OPENAI_API_KEY"))

@app.route("/tts", methods=["GET"])
def tts():
    text = request.args.get("text", "")
    if not text:
        return "Missing 'text' parameter", 400

    voice = request.args.get("voice", "alloy")
    print(f"[tts] Generating speech: '{text}' voice={voice}")

    try:
        response = client.audio.speech.create(
            model="tts-1",
            voice=voice,
            input=text,
            response_format="mp3",
        )
    except Exception as e:
        print(f"[tts] OpenAI error: {e}")
        return str(e), 500

    mp3_bytes = response.content
    print(f"[tts] Got {len(mp3_bytes)} bytes of MP3")

    # Pitch up by 4 semitones to make it "cute/small"
    mp3_fp = io.BytesIO(mp3_bytes)
    audio = AudioSegment.from_file(mp3_fp, format="mp3")
    new_sample_rate = int(audio.frame_rate * (2.0 ** (4.0 / 12.0)))
    bmo_voice = audio._spawn(audio.raw_data, overrides={'frame_rate': new_sample_rate})
    bmo_voice = bmo_voice.set_frame_rate(audio.frame_rate)
    bmo_voice = bmo_voice + 10  # boost volume by 10 dB

    out = io.BytesIO()
    bmo_voice.export(out, format="mp3", bitrate="128k")
    print(f"[tts] Pitched audio: {len(out.getvalue())} bytes")

    return Response(out.getvalue(), mimetype="audio/mpeg")


@app.route("/health", methods=["GET"])
def health():
    return "ok"


if __name__ == "__main__":
    if not os.environ.get("OPENAI_API_KEY"):
        print("WARNING: OPENAI_API_KEY not set. Export it before running:")
        print("  export OPENAI_API_KEY=sk-...")
    app.run(host="0.0.0.0", port=5123, debug=False)
