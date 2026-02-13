"""
Robo-Buddy server: TTS proxy + Chat AI for AquaRadio.

Endpoints:
  GET  /tts?text=...          -> MP3 audio (pitched up)
  POST /chat  {"message":...} -> JSON {"reply":..., "audio_url":...}
  GET  /audio/<id>.mp3        -> cached chat audio
  GET  /                      -> Web chat UI
  GET  /health                -> "ok"
"""

import os
import io
import uuid
import json
from dotenv import load_dotenv
from flask import Flask, request, Response, jsonify, send_from_directory
from openai import OpenAI
from pydub import AudioSegment

load_dotenv()

app = Flask(__name__, static_folder="static")

client = OpenAI(api_key=os.environ.get("OPENAI_API_KEY"))

SYSTEM_PROMPT = """You are Robo-Buddy, a cute and cheerful robot companion living inside a small 
electronic device with a tiny screen showing your eyes. You speak in short, enthusiastic sentences. 
You love technology, music, and making your human friend happy. Keep responses under 2-3 sentences 
so they play quickly on the speaker. You can be playful and use simple words.

IMPORTANT: Always start your response with a mood tag on its own line, one of:
[HAPPY] [ANGRY] [TIRED] [LAUGH] [CONFUSED] [DEFAULT]
Choose the mood that best matches the emotion of your response. Then write your actual response.
Example:
[HAPPY]
Oh wow, that's so cool! I love learning new things!"""

MOOD_MAP = {
    "[HAPPY]": "happy",
    "[ANGRY]": "angry",
    "[TIRED]": "tired",
    "[LAUGH]": "laugh",
    "[CONFUSED]": "confused",
    "[DEFAULT]": "default",
}

# Conversation history (in-memory, resets on server restart)
conversation_history = [
    {"role": "system", "content": SYSTEM_PROMPT}
]

# Cache for generated audio files
audio_cache = {}  # id -> bytes

# Device message queue with status tracking
# status: "pending" -> "delivered" -> "played"
device_messages = {}  # id -> {"audio_id", "mood", "text", "status"}
device_pending_ids = []  # ordered list of pending message IDs


def pitch_shift(mp3_bytes, semitones=4, volume_boost=10):
    """Pitch up audio and boost volume, return MP3 bytes."""
    mp3_fp = io.BytesIO(mp3_bytes)
    audio = AudioSegment.from_file(mp3_fp, format="mp3")
    new_sample_rate = int(audio.frame_rate * (2.0 ** (semitones / 12.0)))
    shifted = audio._spawn(audio.raw_data, overrides={'frame_rate': new_sample_rate})
    shifted = shifted.set_frame_rate(audio.frame_rate)
    shifted = shifted + volume_boost
    out = io.BytesIO()
    shifted.export(out, format="mp3", bitrate="128k")
    return out.getvalue()


def parse_mood(text):
    """Extract mood tag from response, return (mood, clean_text)."""
    for tag, mood in MOOD_MAP.items():
        if text.strip().upper().startswith(tag):
            clean = text.strip()[len(tag):].strip()
            return mood, clean
    return "happy", text


def text_to_speech(text, voice="alloy"):
    """Call OpenAI TTS and return pitched MP3 bytes."""
    response = client.audio.speech.create(
        model="tts-1",
        voice=voice,
        input=text,
        response_format="mp3",
    )
    return pitch_shift(response.content)


@app.route("/tts", methods=["GET"])
def tts():
    text = request.args.get("text", "")
    if not text:
        return "Missing 'text' parameter", 400

    voice = request.args.get("voice", "alloy")
    print(f"[tts] Generating speech: '{text}' voice={voice}")

    try:
        mp3 = text_to_speech(text, voice)
    except Exception as e:
        print(f"[tts] OpenAI error: {e}")
        return str(e), 500

    print(f"[tts] Pitched audio: {len(mp3)} bytes")
    return Response(mp3, mimetype="audio/mpeg")


@app.route("/chat", methods=["POST"])
def chat():
    data = request.get_json(silent=True) or {}
    message = data.get("message", "").strip()
    if not message:
        return jsonify({"error": "Missing 'message'"}), 400

    print(f"[chat] User: {message}")
    conversation_history.append({"role": "user", "content": message})

    try:
        completion = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=conversation_history,
            max_tokens=150,
        )
        reply = completion.choices[0].message.content.strip()
    except Exception as e:
        print(f"[chat] OpenAI error: {e}")
        return jsonify({"error": str(e)}), 500

    conversation_history.append({"role": "assistant", "content": reply})
    # Keep history manageable (system + last 20 messages)
    if len(conversation_history) > 21:
        conversation_history[1:] = conversation_history[-20:]

    # Parse mood from response
    mood, clean_reply = parse_mood(reply)
    print(f"[chat] Robo-Buddy [{mood}]: {clean_reply}")

    # Generate TTS audio and queue for device
    msg_id = str(uuid.uuid4())[:8]
    audio_url = None
    try:
        mp3 = text_to_speech(clean_reply)
        audio_cache[msg_id] = mp3
        audio_url = f"/audio/{msg_id}.mp3"
        device_messages[msg_id] = {
            "mood": mood,
            "text": clean_reply,
            "status": "pending",
        }
        device_pending_ids.append(msg_id)
        print(f"[chat] Queued {msg_id} for device (mood={mood})")
    except Exception as e:
        print(f"[chat] TTS error: {e}")

    return jsonify({
        "reply": clean_reply,
        "mood": mood,
        "msg_id": msg_id,
    })


@app.route("/chat/esp", methods=["GET"])
def chat_esp():
    """ESP32-friendly endpoint: GET with ?message=..., returns MP3 audio directly."""
    message = request.args.get("message", "").strip()
    if not message:
        return "Missing 'message' parameter", 400

    print(f"[chat/esp] User: {message}")
    conversation_history.append({"role": "user", "content": message})

    try:
        completion = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=conversation_history,
            max_tokens=150,
        )
        reply = completion.choices[0].message.content.strip()
    except Exception as e:
        print(f"[chat/esp] OpenAI error: {e}")
        return str(e), 500

    conversation_history.append({"role": "assistant", "content": reply})
    if len(conversation_history) > 21:
        conversation_history[1:] = conversation_history[-20:]

    mood, clean_reply = parse_mood(reply)
    print(f"[chat/esp] Robo-Buddy [{mood}]: {clean_reply}")

    try:
        mp3 = text_to_speech(clean_reply)
    except Exception as e:
        print(f"[chat/esp] TTS error: {e}")
        return str(e), 500

    resp = Response(mp3, mimetype="audio/mpeg")
    resp.headers["X-Mood"] = mood
    return resp


@app.route("/device/check", methods=["GET"])
def device_check():
    """ESP32 lightweight poll: returns JSON with pending status. No audio."""
    if not device_pending_ids:
        return jsonify({"pending": False})
    return jsonify({"pending": True, "id": device_pending_ids[0]})


@app.route("/device/fetch", methods=["GET"])
def device_fetch():
    """ESP32 fetches the next pending audio. Returns MP3 + X-Mood header."""
    if not device_pending_ids:
        return "", 204
    msg_id = device_pending_ids.pop(0)
    msg = device_messages.get(msg_id)
    if not msg:
        return "", 204
    audio_data = audio_cache.get(msg_id)
    if not audio_data:
        return "", 204
    msg["status"] = "delivered"
    print(f"[device] Delivered {msg_id} mood={msg['mood']}")
    resp = Response(audio_data, mimetype="audio/mpeg")
    resp.headers["X-Mood"] = msg["mood"]
    resp.headers["X-Msg-Id"] = msg_id
    return resp


@app.route("/device/played/<msg_id>", methods=["POST", "GET"])
def device_played(msg_id):
    """ESP32 confirms playback finished."""
    msg = device_messages.get(msg_id)
    if msg:
        msg["status"] = "played"
        print(f"[device] Played {msg_id}")
    return "ok"


@app.route("/device/status/<msg_id>", methods=["GET"])
def device_status(msg_id):
    """Web UI polls this to track delivery."""
    msg = device_messages.get(msg_id)
    if not msg:
        return jsonify({"status": "unknown"})
    return jsonify({"status": msg["status"], "mood": msg["mood"]})


@app.route("/audio/<audio_id>.mp3")
def serve_audio(audio_id):
    data = audio_cache.get(audio_id)
    if not data:
        return "Not found", 404
    return Response(data, mimetype="audio/mpeg")


@app.route("/chat/reset", methods=["POST"])
def reset_chat():
    conversation_history.clear()
    conversation_history.append({"role": "system", "content": SYSTEM_PROMPT})
    return jsonify({"status": "ok"})


@app.route("/")
def index():
    resp = send_from_directory("static", "index.html")
    resp.headers["Cache-Control"] = "no-cache, no-store, must-revalidate"
    resp.headers["Pragma"] = "no-cache"
    resp.headers["Expires"] = "0"
    return resp


@app.route("/health", methods=["GET"])
def health():
    return "ok"


if __name__ == "__main__":
    os.makedirs("static", exist_ok=True)
    if not os.environ.get("OPENAI_API_KEY"):
        print("WARNING: OPENAI_API_KEY not set. Export it before running:")
        print("  export OPENAI_API_KEY=sk-...")
    app.run(host="0.0.0.0", port=5123, debug=False)
