FROM python:3.12-slim
ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1 PANDA_DATA=/data PANDA_PORT=8080
WORKDIR /opt/pandahub
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt && useradd --system --uid 10001 --create-home panda && mkdir /data && chown panda:panda /data
COPY app ./app
COPY web ./web
USER panda
EXPOSE 8080
VOLUME ["/data"]
CMD ["python", "-m", "app.hub"]
