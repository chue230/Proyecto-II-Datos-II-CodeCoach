FROM gcc:13-bookworm

# Utilidades necesarias
RUN apt-get update && apt-get install -y --no-install-recommends \
    time coreutils procps bash ca-certificates \
 && rm -rf /var/lib/apt/lists/*

# Usuario no privilegiado
RUN useradd -ms /bin/bash sandbox
USER sandbox

WORKDIR /work

# Script de entrada que compila y ejecuta con límites
COPY --chown=sandbox:sandbox run.sh /usr/local/bin/run_sandbox.sh
RUN chmod +x /usr/local/bin/run_sandbox.sh

ENTRYPOINT ["/usr/local/bin/run_sandbox.sh"]
