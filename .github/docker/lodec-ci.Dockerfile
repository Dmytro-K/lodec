FROM ubuntu:26.04

LABEL org.opencontainers.image.source="https://github.com/Dmytro-K/lodec"
LABEL org.opencontainers.image.description="Build environment for lodec CI"
LABEL org.opencontainers.image.licenses="BSD-2-Clause"

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
    && apt-get install --yes --no-install-recommends \
        build-essential \
        ca-certificates \
        cmake \
        doxygen \
        git \
        graphviz \
        libsndfile1-dev \
        pkg-config \
    && rm -rf /var/lib/apt/lists/*
