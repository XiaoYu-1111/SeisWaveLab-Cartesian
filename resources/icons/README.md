# 正式程序图标

- `SeisWaveLab.png`：规则网格、水平四层地层与发光波纹，来源于曲网格对话中生成的 `seiswave-regular-v1.png`。
- `SeisWaveLab.ico`：Windows EXE 图标，包含 16/24/32/48/64/128/256 像素。
- 构建时将本目录 PNG 复制为运行目录中的 `resource_CUDA_V1/images/icon_Seis.png`。
- CMake 将 ICO 编入 Windows 资源；当前 PNG/ICO 是正式设计，早期草案已清理，仅保留当前设计。
