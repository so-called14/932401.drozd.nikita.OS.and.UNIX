# Описание
Сервис для обработки аудиофайлов. Доступны операции обрезки, конвертации, получения метаданных.  
Репозиторий содержит два аудиофайла для тестирования - broken.wav и short.wav
# Запуск и тестирование
sudo docker compose up --build -d
## Масштабирование
sudo docker compose up --scale worker=4 -d  
В отдельном терминале логи  
sudo docker compose logs -f worker  
В первом терминале запустить 4 работы  
curl -s -F "file=@short.wav" -F "operation=convert" -F "format=mp3" -F "bitrate=320k" localhost:8000/jobs  
Посмотреть логи во втором терминале
## Обрезка
curl -s -F "file=@short.mp3" -F "operation=cut" -F "start=10" -F "end=20" localhost:8000/jobs  
Скопировать job_id, потом вставить в следующую команду, чтобы посмотреть статус операции  
curl -s localhost:8000/jobs/<job_id>
## Метаданные
Скачать файл  
curl -o cut.mp3 localhost:8000/files/<job_id>/cut_10-20.mp3  
curl -s -F "file=@cut.mp3" -F "operation=metadata" localhost:8000/jobs  
job_id  
curl -s localhost:8000/jobs/<job_id>
## Конвертация
curl -s -F "file=@short.wav" -F "operation=convert" -F "format=mp3" -F "bitrate=192k" localhost:8000/jobs  
job_id  
curl -s localhost:8000/jobs/<job_id>  
Скачать файл и посмотреть битрейт с помошью metadata  
curl -o converted.mp3 localhost:8000/files/<job_id>/converted.mp3  
curl -s -F "file=@converted.mp3" -F "operation=metadata" localhost:8000/jobs  
job_id  
curl -s localhost:8000/jobs/<job_id>
## Битый файл не роняет программу
curl -s -F "file=@broken.wav" -F "operation=convert" -F "format=mp3" -F "bitrate=192k" localhost:8000/jobs  
job_id  
curl -s localhost:8000/jobs/<job_id>
# Удалить всё
sudo docker compose down --rmi all
