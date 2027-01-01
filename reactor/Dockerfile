# Independent upstream Reactor Core: pinned source; no modifications or vendoring.
FROM rust:bookworm AS build
ARG REACTOR_REV=b3eab2cccdebd63b6d398df4ecbf61c07d66f0f1
RUN apt-get update && apt-get install -y --no-install-recommends git ca-certificates cmake make gcc g++ pkg-config python3 python3-protobuf protobuf-compiler libssl-dev libevent-dev zlib1g-dev libzstd-dev libclang-dev clang && rm -rf /var/lib/apt/lists/*
WORKDIR /src
RUN git clone https://gitlab.com/psreactor/core.git reactor && cd reactor && git checkout --detach "$REACTOR_REV" && git submodule update --init third_party/chiaki-ng && git -C third_party/chiaki-ng submodule update --init third-party/nanopb third-party/jerasure third-party/gf-complete third-party/curl
WORKDIR /src/reactor
RUN cargo build --release --locked -p reactor && mkdir /out && cp target/release/reactor /out/ && cp -a web /out/web && cp -a crates/reactor/macros /out/builtin-macros && cp -a LICENSE THIRD_PARTY_NOTICES.md licenses README.md SETUP.md /out/ && git rev-parse HEAD > /out/UPSTREAM-COMMIT
FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates iputils-ping libssl3 libevent-2.1-7 zlib1g libzstd1 libgcc-s1 libstdc++6 libprotobuf32 && rm -rf /var/lib/apt/lists/* && useradd --create-home --uid 10002 reactor && mkdir -p /home/reactor/.config/reactor && chown -R reactor:reactor /home/reactor
COPY --from=build /out /opt/reactor
WORKDIR /opt/reactor
ENV HOME=/home/reactor
USER reactor
EXPOSE 8091
ENTRYPOINT ["/opt/reactor/reactor"]
CMD ["run"]
