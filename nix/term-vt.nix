{ config, lib, pkgs, ... }:

let
  cfg = config.services.term-vt;
  vtStr = toString cfg.vt;
  ttyName = "tty${vtStr}";
  libPath = lib.makeLibraryPath [
    pkgs.freetype
    pkgs.fontconfig
    pkgs.harfbuzz
    pkgs.zlib
    pkgs.libpng
    pkgs.libjpeg_turbo
    pkgs.libxkbcommon
    pkgs.libdrm
    pkgs.libglvnd
    pkgs.libgbm
    pkgs.seatd
    pkgs.udev
    pkgs.linux-pam
    pkgs.systemd
  ];
  args = lib.concatStringsSep " " (
    [ "--kms" "--login" "--vt" vtStr "--font" cfg.font "--font-size" (toString cfg.fontSize) ]
    ++ cfg.extraArgs
  );
in
{
  options.services.term-vt = {
    enable = lib.mkEnableOption "term DRM/KMS boot VT console";

    package = lib.mkOption {
      type = lib.types.path;
      description = "Path to the installed term binary.";
    };

    vt = lib.mkOption {
      type = lib.types.ints.between 1 12;
      default = 3;
      description = "Virtual terminal number (test on 3 first, then move to 1).";
    };

    font = lib.mkOption {
      type = lib.types.str;
      default = "monospace";
      description = "Fontconfig family or absolute TTF/OTF font path.";
    };

    fontSize = lib.mkOption {
      type = lib.types.int;
      default = 16;
      description = "Font pixel size.";
    };

    silentBoot = lib.mkOption {
      type = lib.types.bool;
      default = false;
      description = "Add quiet kernel console params for flicker-free handoff into term.";
    };

    extraArgs = lib.mkOption {
      type = lib.types.listOf lib.types.str;
      default = [];
      description = "Additional CLI arguments passed to term.";
    };
  };

  config = lib.mkIf cfg.enable {
    boot.kernelParams = lib.mkIf cfg.silentBoot [
      "quiet"
      "loglevel=3"
      "vt.global_cursor_default=0"
    ];

    systemd.services."getty@${ttyName}".enable = false;

    systemd.services."term@${ttyName}" = {
      description = "term DRM/KMS virtual terminal on ${ttyName}";
      wantedBy = [ "getty.target" ];
      after = [ "systemd-user-sessions.service" "systemd-logind.service" "plymouth-quit-wait.service" ];
      conflicts = [ "getty@${ttyName}.service" ];
      environment = {
        LD_LIBRARY_PATH = libPath;
        XDG_SEAT = "seat0";
        XDG_VTNR = vtStr;
      };
      serviceConfig = {
        ExecStart = "${cfg.package} ${args}";
        Restart = "always";
        RestartSec = "1s";
        TTYPath = "/dev/${ttyName}";
        StandardInput = "tty";
        StandardOutput = "journal";
        StandardError = "journal";
        TTYReset = true;
        TTYVHangup = true;
        TTYVTDisallocate = true;
        UtmpIdentifier = ttyName;
        UtmpMode = "init";
      };
    };
  };
}
