HW-75 Keyboard
==========

> **警告（不要烧录）**：本目录是上游 ZMK 版本的 HW-75 Keyboard 配置，**不是**目前
> HW-75 主键盘使用的固件。HW-75 主键盘为 QMK（STM32F103，`hw75-qmk` repo，
> VID `0x1337` / PID `0x0113`）；误刷本目录产生的 ZMK `hw75_keyboard` UF2 会导致
> 主键盘无法正常识别（Windows 显示「USB device not recognized」）。
>
> 本目录仅保留作为上游源码参考，且已从默认 CI 矩阵移除，本仓库 release 不再提供
> 此板的固件。主键盘固件请使用 `hw75-qmk`。

本目录是 HW-75 键盘主体的 ZMK 配置。

## PCB

本配置支持下列版本的 PCB。烧录时请注意区分：

| PCB 版本 | 文件前缀 | 备注 |
|--------|--------------------|------|
| Ver1.1 | `hw75_keyboard@1.1-zmk` | [立创开源](https://oshwhub.com/pengzhihui/b11afae464c54a3e8d0f77e1f92dc7b7)版，大部分开源团使用的版本 |
| Ver1.2 | `hw75_keyboard@1.2-zmk` | Xikii 500 人试做团、哔哩哔哩会员购版 |

## 烧录

主键盘请使用 `hw75-qmk` 编译并烧录 QMK 固件；本仓库 release 已不再提供 ZMK
`hw75_keyboard` 固件。以下步骤仅保留作为上游 ZMK 版本的历史参考：

1. 从 [Releases](https://github.com/xingrz/zmk-config_helloword_hw-75/releases/latest) 下载最新的固件。请注意区分 PCB 版本；
2. 参考[固件更新说明](https://github.com/xingrz/zmk-config_helloword_hw-75/wiki/%E5%9B%BA%E4%BB%B6%E6%9B%B4%E6%96%B0-(%E9%94%AE%E7%9B%98))完成准备工作，并烧入固件。

## 快速定制

默认 GitHub Actions workflow 已不再构建 `hw75_keyboard` 板；若仍要自行编译，请在本机
参考下方「二次开发」以 `west build` 编译，或在 fork 的 workflow 中手动加回此板。

### 布局

![keymap](keymap.png)

本固件默认布局屏蔽了触摸条。如需更改布局，你可以将本仓库 Fork 到自己账号下之后使用
[ZMK Keymap Editor](https://nickcoutsos.github.io/keymap-editor/) 修改，或手动编辑
[`hw75_keyboard.keymap`](/config/hw75_keyboard.keymap) 文件，然后在本机编译。

### 灯效

ZMK 默认带了几种灯效。可以通过 Fn 组合键切换：

* `Fn` + `Tab`: 开关
* `Fn` + `Q`/`A`: 切换效果
* `Fn` + `W`/`S`: 调整亮度
* `Fn` + `E`/`D`: 调整色相
* `Fn` + `R`/`F`: 调整饱和度
* `Fn` + `T`/`G`: 调整动画速度

## 二次开发

参考 [ZMK 的上手文档](https://zmk.dev/docs/development/setup#prerequisites)。

```sh
west init -l config
west update
west zephyr-export
west build -p -s zmk/app -b hw75_keyboard -- -DZMK_CONFIG=$PWD/config
west flash
```

默认会构建最新 PCB 版本的配置。如果你需要构建不同版本，可以使用下面的命令：

```sh
west build -p -s zmk/app -b hw75_keyboard@1.1 -- -DZMK_CONFIG=$PWD/config -DKEYMAP_FILE=$PWD/config/hw75_keyboard.keymap
```

## 相关链接

* [使用开源的 DAPLink 调试器及 pyOCD 烧录程序](https://github.com/peng-zhihui/HelloWord-Keyboard/discussions/76)
* [一个只有 4KB 的 DFU bootloader](https://github.com/peng-zhihui/HelloWord-Keyboard/discussions/77)
