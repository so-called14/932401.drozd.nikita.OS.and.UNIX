# Dockerfile собирает единый образ для API и воркера

FROM python:3.12-slim

# ffmpeg/ffprobe нужны воркеру
RUN apt-get update && apt-get install -y --no-install-recommends ffmpeg && rm -rf /var/lib/apt/lists/*

# создает директорию для всего приложения
WORKDIR /app
COPY requirements.txt .
# установка пакетов
RUN pip install --no-cache-dir -r requirements.txt
# копирование в текущую директорию
COPY common.py api.py worker.py ./

# ENTRYPOINT общий, CMD задаётся в compose (роль контейнера)
# чем запускаем (Python)
ENTRYPOINT ["python", "-m"]
# что запускаем (модуль)
CMD ["api"]