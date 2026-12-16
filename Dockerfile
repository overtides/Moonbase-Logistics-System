
# Stage 1: Build the server
FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ \
    make \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY server.cpp logistics.cpp ./
COPY logistics.h ./

RUN g++ -std=c++20 -Wall -Wextra -pthread \
    server.cpp logistics.cpp \
    -o server

# Stage 2: Run the server
FROM debian:bookworm-slim AS runtime

WORKDIR /app

COPY --from=builder /app/server ./server
COPY server.conf items.db ./

EXPOSE 3490

ENTRYPOINT ["./server"]
CMD ["server.conf"]