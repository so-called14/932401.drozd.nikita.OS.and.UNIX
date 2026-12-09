import sys
import signal
import json
import subprocess
from pathlib import Path
from common import get_redis, get_channel, QUEUE, RESULT_DIR

red = get_redis()

def exit_handler(*_):
    sys.exit(0)

signal.signal(signal.SIGTERM, exit_handler)
signal.signal(signal.SIGINT, exit_handler)

def set_status(job_id: str, status: str, **extra):
    mapping = {"status": status}
    
    if "result" in extra:
        mapping["result"] = json.dumps(extra["result"])

    if "error" in extra:
        mapping["error"] = str(extra["error"])

    red.hset(f"job:{job_id}", mapping=mapping)

def metadata(src: str) -> dict:
    out = subprocess.run(
        ["ffprobe", "-v", "quiet", "-print_format", "json", "-show_format", "-show_streams", src],
        capture_output=True, text=True, check=True, timeout=60,
    ).stdout

    return json.loads(out)

def process(job: dict) -> dict:
    source = job["source"]
    operation = job["operation"]
    params = job["params"]
    out_dir = Path(RESULT_DIR) / job["job_id"]
    out_dir.mkdir(parents=True, exist_ok=True)

    if operation == "metadata":
        meta = metadata(source)
        format = meta.get("format", {})
        result = {
            "duration": float(format.get("duration", 0)),
            "bitrate": int(format.get("bit_rate", 0)) if format.get("bit_rate") else None,
            "format": format.get("format_name"),
            "streams": [
                {"codec": streams.get("codec_name"), "channels": streams.get("channels"), "sample_rate": streams.get("sample_rate")}
                for streams in meta.get("streams", [])
            ],
        }

        return {"metadata": result}

    if operation == "cut":
        start, end = float(params["start"]), float(params["end"])
        meta = metadata(source)
        duration = float(meta["format"]["duration"])

        if start < 0 or end <= start or end > duration + 1e-3:
            raise ValueError(f"invalid range: start={start}, end={end}, duration={duration}")
        
        out = out_dir / f"cut_{int(start)}-{int(end)}.mp3"

        subprocess.run(
            ["ffmpeg", "-y", "-ss", str(start), "-to", str(end), "-i", source, "-c:a", "libmp3lame", str(out)],
            check=True, timeout=600,
        )

        return {"file": f"{job['job_id']}/{out.name}"}

    if operation == "convert":
        out = out_dir / f"converted.{params['format']}"

        subprocess.run(
            ["ffmpeg", "-y", "-i", source, "-b:a", params["bitrate"], str(out)],
            check=True, timeout=600,
        )

        return {"file": f"{job['job_id']}/{out.name}"}

    raise ValueError(f"unknown operation: {operation}")

def handler(chan, method, props, body):
    job = json.loads(body)
    job_id = job["job_id"]

    try:
        set_status(job_id, "processing")
        result = process(job)
        set_status(job_id, "done", result=result)
        chan.basic_ack(delivery_tag=method.delivery_tag)

    except Exception as err:
        set_status(job_id, "failed", error=err)
        # без requeue — уйдёт в DLQ (если настроена) или потеряется
        chan.basic_nack(delivery_tag=method.delivery_tag, requeue=False)

def main():
    channel = get_channel()

    channel.queue_declare(queue=QUEUE, durable=True)
    channel.basic_qos(prefetch_count=1)
    channel.basic_consume(queue=QUEUE, on_message_callback=handler)

    print("worker started", flush=True)
    channel.start_consuming()

if __name__ == "__main__":
    main()