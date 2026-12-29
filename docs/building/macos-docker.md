# Build Instructions using Docker and macOS (Apple Silicon)

This guide uses the EdgeTX build container with [OrbStack](https://orbstack.dev/), and shows `simu`, Companion and Simulator as normal macOS windows over Wayland. XQuartz is not needed.

!!! note
    If you only want to build firmware, you don't need any of this. The default `edgetx-dev` devcontainer works as is.

## Requirements

- An Apple Silicon Mac running macOS 15 or later
- OrbStack 2.3.0 or later, which added support for Linux GUI apps
- [Visual Studio Code](https://code.visualstudio.com/) with the [Dev Containers](https://marketplace.visualstudio.com/items?itemName=ms-vscode-remote.remote-containers) extension, if you want to use the devcontainer

## How it works

OrbStack provides its Wayland display to its Linux machines, but not to Docker containers. A small Linux machine named `wl` bridges the two using [waypipe](https://gitlab.freedesktop.org/mstoeckl/waypipe):

```text
app in container -> waypipe -> /srv/wl/wp.sock -> waypipe in wl machine -> OrbStack -> macOS window
```

## Create the bridge machine

You only need to do this once. In a macOS terminal, create the machine:

```bash
orb create ubuntu:jammy wl
```

Then install waypipe and set it up to run as a service:

```bash
orb -m wl -u root env BRIDGE_USER="$USER" bash <<'EOS'
apt-get update </dev/null && apt-get install -y waypipe </dev/null
install -d -m 777 /srv/wl
cat > /etc/systemd/system/waypipe-bridge.service <<EOF
[Unit]
Description=Waypipe bridge to the OrbStack Wayland compositor

[Service]
User=$BRIDGE_USER
Environment=WAYLAND_DISPLAY=/run/orbstack-wayland/wayland-0
Environment=XDG_RUNTIME_DIR=/tmp
ExecStartPre=/bin/rm -f /srv/wl/wp.sock
ExecStart=/usr/bin/waypipe --socket /srv/wl/wp.sock client
Restart=always
RestartSec=2

[Install]
WantedBy=multi-user.target
EOF
systemctl daemon-reload
systemctl enable waypipe-bridge
systemctl restart waypipe-bridge
EOS
```

Check that it is running. This should print `active`:

```bash
orb -m wl systemctl is-active waypipe-bridge
```

!!! note
    Use Ubuntu 22.04 (`jammy`) for this machine, so that its waypipe version matches the one in the build container.

## Start the devcontainer

1. Open the repository in Visual Studio Code.
2. Run **Dev Containers: Reopen in Container** from the Command Palette.
3. Choose **edgetx-dev (macOS OrbStack Wayland)**.

This starts the `wl` machine if needed, and sets up Wayland and sound in the container. GUI apps can then be started directly from the container's terminal, e.g. `./simu`.

## Without Visual Studio Code

Start the bridge machine, then the container, from your local repository folder:

```bash
orb start wl
docker run --name="ETXDocker" -it --rm \
  --mount src="$(pwd)",target="/src",type=bind \
  -w /src \
  -v /mnt/machines/wl/srv/wl:/wl \
  --device /dev/snd \
  -e XDG_RUNTIME_DIR=/tmp \
  -e QT_QPA_PLATFORM=wayland \
  -e SDL_VIDEODRIVER=wayland \
  ghcr.io/edgetx/edgetx-dev bash
```

In the container, install the extra packages:

```bash
apt-get update && apt-get install -y --no-install-recommends waypipe libasound2 pulseaudio
```

Companion only plays sound through PulseAudio, so start a server for it:

```bash
pulseaudio -n -D --use-pid-file=no --exit-idle-time=-1 -L "module-alsa-sink device=plughw:0" -L module-native-protocol-unix
```

Then start GUI apps through waypipe:

```bash
waypipe --socket /wl/wp.sock server -- ./simu
```

## Building

The build commands are the same as in the Windows Docker guide. See [Building the firmware](windows-docker.md#building-the-firmware) and [Build Companion and Simulator](windows-docker.md#build-companion-and-simulator).

## Troubleshooting

**`simu` exits with `dsp: No such audio device`**

`libasound2` is missing, or the container was started without `--device /dev/snd`.

**Companion plays no sound, and logs `No audio device detected`**

The PulseAudio server isn't running in the container. Start it with the `pulseaudio` command from [Without Visual Studio Code](#without-visual-studio-code). Its warning about running as root can be ignored.

**No window appears, or the app can't connect to a display**

Check that the bridge is running, and restart it if needed:

```bash
orb start wl
orb -m wl -u root systemctl restart waypipe-bridge
```

In the devcontainer, also check `/tmp/waypipe.log`.

**Simulator reports `No simulator libraries available`**

The WASM simulator modules haven't been built, or weren't copied next to Companion. See [Build Companion and Simulator](windows-docker.md#build-companion-and-simulator).
