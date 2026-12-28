# pot.cbl -> cobol2rust (machine backend, static C calls) -> Rust -> rustc -> one binary
FROM rust:1-slim-trixie AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends python3 git ca-certificates \
 && rm -rf /var/lib/apt/lists/*
ARG COBFRONT_REV=a00c5be3c95c392696cd5bad070a9ee772aa3580
ARG COBOL2RUST_REV=2b05cbe5d7ab9cf6dce46d6553b2f084d988c3ed
RUN git clone -q https://github.com/cobolverse/cobfront /cobfront \
 && git -C /cobfront checkout -q $COBFRONT_REV \
 && cargo build -q --release --manifest-path /cobfront/Cargo.toml
RUN git clone -q https://github.com/cobolverse/cobol2rust /cobol2rust \
 && git -C /cobol2rust checkout -q $COBOL2RUST_REV
WORKDIR /src
COPY pot.cbl .
RUN COBOL2RUST_COBFRONT=/cobfront/target/release/cobfront \
    python3 /cobol2rust/cobol2rust.py pot.cbl --backend machine --static-call -o pot.rs \
 && rustc -C opt-level=3 -C target-cpu=x86-64-v3 -C codegen-units=1 -C panic=abort \
    pot.rs -o pot

FROM debian:trixie-slim
COPY --from=build /src/pot /pot
EXPOSE 8080
CMD ["/pot"]
