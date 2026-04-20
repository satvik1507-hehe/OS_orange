FROM ubuntu:22.04

RUN apt-get update && apt-get install -y \
    gcc \
    build-essential \
    libssl-dev \
    xxd \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . /app/

ENV PES_AUTHOR="Satvik Lokesh <PES1UG24CS423>"
