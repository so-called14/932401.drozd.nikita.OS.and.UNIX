import os
import redis
import pika

RABBIT_HOST = os.getenv("RABBIT_HOST", "rabbitmq")
REDIS_HOST = os.getenv("REDIS_HOST", "redis")
QUEUE = "audio.jobs"

DATA_DIR = "/data"
UPLOAD_DIR = f"{DATA_DIR}/uploads"
RESULT_DIR = f"{DATA_DIR}/results"

os.makedirs(UPLOAD_DIR, exist_ok=True)
os.makedirs(RESULT_DIR, exist_ok=True)


def get_redis() -> redis.Redis:
    return redis.Redis(host=REDIS_HOST, port=6379, decode_responses=True)


def get_channel() -> pika.adapters.blocking_connection.BlockingChannel:
    conn = pika.BlockingConnection(pika.ConnectionParameters(RABBIT_HOST))
    return conn.channel()