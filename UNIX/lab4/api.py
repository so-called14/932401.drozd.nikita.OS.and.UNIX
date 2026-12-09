import uuid
import shutil
import json
import pika
from fastapi import FastAPI, UploadFile, File, Form, HTTPException
from pydantic import BaseModel
from pathlib import Path
from fastapi.responses import FileResponse
from common import get_redis, get_channel, QUEUE, UPLOAD_DIR, RESULT_DIR

app = FastAPI()
# один клиент Redis на процесс
red = get_redis()

class JobStatus(BaseModel):
    job_id: str
    status: str
    result: dict | None = None
    error: str | None = None

@app.post("/jobs", response_model=JobStatus, status_code=202)
def create_job(
    file: UploadFile = File(...),
    operation: str = Form(...),
    format: str = Form("mp3"),
    bitrate: str = Form("192k"),
    start: float = Form(0.0),
    end: float = Form(0.0),
):
    if operation not in ("convert", "cut", "metadata"):
        raise HTTPException(400, "available operations: convert, cut, metadata")

    job_id = uuid.uuid4().hex
    extension = Path(file.filename).suffix or ".bin"
    source = Path(UPLOAD_DIR) / f"{job_id}{extension}"

    with source.open("wb") as f:
        shutil.copyfileobj(file.file, f)

    job_data = {
        "job_id": job_id,
        "operation": operation,
        "source": str(source),
        "params": {
            "format": format, "bitrate": bitrate,
            "start": start, "end": end,
        },
    }

    red.hset(f"job:{job_id}", mapping={"status": "pending", "result": ""})
    red.expire(f"job:{job_id}", 3600)

    channel = get_channel()
    channel.queue_declare(queue=QUEUE, durable=True)
    channel.basic_publish(
        exchange="",
        routing_key=QUEUE,
        body=json.dumps(job_data),
        properties=pika.BasicProperties(delivery_mode=2),
    )

    return JobStatus(job_id=job_id, status="pending")

@app.get("/jobs/{job_id}", response_model=JobStatus)
def get_job(job_id: str):
    data = red.hgetall(f"job:{job_id}")

    if not data:
        raise HTTPException(404, "job not found")
    
    return JobStatus(
        job_id=job_id,
        status=data.get("status", "unknown"),
        result=json.loads(data["result"]) if data.get("result") else None,
        error=data.get("error"),
    )

@app.get("/files/{job_id}/{name}")
def get_file(job_id: str, name: str):
    path = Path(RESULT_DIR) / job_id / name

    if not path.is_file():
        raise HTTPException(404, "file not found")
    
    return FileResponse(path)