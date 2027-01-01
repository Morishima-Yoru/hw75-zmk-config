## 主要变更

> 稍后补充

## 下载链接

| PCB 版本 / 格式 | BIN | HEX | UF2 |
| -------- | --- | --- | --- |
| 扩展 @ A | [hw75_dynamic@A-zmk.bin] | [hw75_dynamic@A-zmk.hex] | [hw75_dynamic@A-zmk.uf2] |
| 扩展 @ B | [hw75_dynamic@B-zmk.bin] | [hw75_dynamic@B-zmk.hex] | [hw75_dynamic@B-zmk.uf2] |

## 重要提醒

1. 扩展模块支持通过上位机调整参数，请阅读[上位机驱动]了解详情；
2. 请根据 Bootloader 选择对应的固件格式，详见 [Bootloader]；
3. 请注意区分 PCB 版本，详见[固件更新 (扩展)]；
4. HW-75 主键盘使用 QMK 固件（`hw75-qmk`），本仓库 release 仅提供 Dynamic 扩展模块固件；
   旧版 ZMK `hw75_keyboard` 已停止发布。

[hw75_dynamic@A-zmk.bin]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@A-zmk.bin
[hw75_dynamic@A-zmk.hex]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@A-zmk.hex
[hw75_dynamic@A-zmk.uf2]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@A-zmk.uf2
[hw75_dynamic@B-zmk.bin]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@B-zmk.bin
[hw75_dynamic@B-zmk.hex]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@B-zmk.hex
[hw75_dynamic@B-zmk.uf2]: https://github.com/xingrz/zmk-config_helloword_hw-75/releases/download/{{TAG}}/hw75_dynamic@B-zmk.uf2

[上位机驱动]: https://github.com/xingrz/zmk-config_helloword_hw-75/wiki/%E4%B8%8A%E4%BD%8D%E6%9C%BA%E9%A9%B1%E5%8A%A8
[Bootloader]: https://github.com/xingrz/zmk-config_helloword_hw-75/wiki/Bootloader
[固件更新 (扩展)]: https://github.com/xingrz/zmk-config_helloword_hw-75/wiki/%E5%9B%BA%E4%BB%B6%E6%9B%B4%E6%96%B0-(%E6%89%A9%E5%B1%95)
