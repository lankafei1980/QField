[![Read the Docs](https://img.shields.io/badge/Read-the%20Docs-green.svg)](https://docs.qfield.org/)
[![Community Platform](https://img.shields.io/discourse/topics?server=https://community.qfield.org)](https://community.qfield.org)
[![Sponsor](https://img.shields.io/static/v1?label=Support&message=%E2%9D%A4)](https://github.com/sponsors/opengisch)
[![Contribute](https://img.shields.io/static/v1?label=Contribute&message=💪)](#contribute)
[![Release](https://img.shields.io/github/release/opengisch/QField.svg?label=Release)](https://github.com/opengisch/QField/releases)
[![OpenSSF Best Practices](https://www.bestpractices.dev/projects/8392/badge)](https://www.bestpractices.dev/projects/8392)
[![Digital Public Good](https://img.shields.io/badge/Digital%20Public%20Good-verified-brightgreen)](https://www.digitalpublicgoods.net/r/qfield)
[![QFieldCloud](https://img.shields.io/badge/QFieldCloud-GitHub-blue)](https://github.com/opengisch/QFieldCloud)

# QField for QGIS

A simplified touch-optimized interface for QGIS in the field.

[![Visit QField's homepage](https://github.com/user-attachments/assets/88771ae0-3701-4cf4-8d8c-cd295c0831b1)](https://qfield.org)

## 🧭 About QField

QField works fully offline or connected, and supports seamless synchronization with the optional [**QFieldCloud** platform](https://qfield.cloud) for collaborative field-to-office workflows.
You can find the open-source QFieldCloud backend on GitHub here: [github.com/opengisch/QFieldCloud](https://github.com/opengisch/QFieldCloud)

QField is officially recognized as a [Digital Public Good](https://digitalpublicgoods.net/r/qfield) for its contributions to open, inclusive, and sustainable digital development.

Explore the full [QField documentation](https://docs.qfield.org/) and connect with other users part of our [growing community](https://community.qfield.org/).

## 📲 Get QField
<p align="center">
  <a href="https://play.google.com/store/apps/details?id=ch.opengis.qfield"><img src="https://qfield.org/images/play_store.png" alt="Get it on Google Play" height="60"/></a>
  <a href="https://apps.microsoft.com/detail/xp99h3bcx4bw7f"><img src="https://qfield.org/images/download_windows.png" alt="Get it on Microsoft Store" height="60"/></a>
  <a href="https://apps.apple.com/app/qfield-for-qgis/id1531726814"><img src="https://qfield.org/images/app_store.png" alt="Get it on the App Store" height="60"/></a>
</p>
<p align="center">
  <a href="https://qfield.org/get-latest?platform=linux"><img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/linux/linux-original.svg" alt="Linux" width="20"/>Download for Linux</a>
  <a href="https://qfield.org/get-latest?platform=macos"><img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/apple/apple-original.svg" alt="macOS" width="20"/>Download for macOS</a>
</p>

### All Platforms
📦 Prefer direct downloads or older versions?  Check out the full list of releases on [GitHub Releases](https://github.com/opengisch/QField/releases)

### Get master (unstable) version

We automatically publish the latest master build to a [dedicated channel on the playstore](https://play.google.com/store/apps/details?id=ch.opengis.qfield_dev). You'll need to [join the beta program](https://play.google.com/apps/testing/ch.opengis.qfield_dev) to start getting the latest version.

Please remember that this is the latest development build and is not meant for production.

## Contribute

QField is an open source project, licensed under the terms of the GPLv2 or later. This means that it is free to use and modify and will stay like that.

We are very happy if this app helps you to get your job done or in whatever creative way you may use it.

If you found it useful, we will be even happier if you could give something back. A couple of things you can do are

 * Rate the app [★★★★★](https://play.google.com/store/apps/details?id=ch.opengis.qfield&hl=en#details-reviews)
 * Write about your experience (please [let us know](mailto:sales@qfield.cloud)!)
 * [Help with the documentation](https://github.com/opengisch/QField-docs#documentation-process)
 * [Translate the documentation](https://github.com/opengisch/QField-docs#translation-process) or [the app](https://explore.transifex.com/opengisch/qfield-for-qgis/)
 * [Sponsor a feature](https://qfield.org/support-us/)
 * And just drop by to say thank you or have a beer with us next time you meet OPENGIS.ch at a conference

## Share

The world loves to hear about the usage of QField, follow us or share your story on your favorite channel

[![share on linkedin](images/icons/linkedin.svg)](https://www.linkedin.com/company/qfield)
[![share on bluesky](images/icons/bluesky.svg)](https://bsky.app/profile/qfield.org)
[![share on mastodon](images/icons/mastodon.svg)](https://fosstodon.org/@qfield)

## Development

For development information, refer to the dedicated [developer documentation](doc/dev.md).

## Verify Authenticity of the App packages (Android only)

SHA-256 hash of signing certificate:

```5a7dd946a4b700c081a5bd375dbc8f0d11aa89d53832567ce5b8a92088e0e898```

Use the following command to verify the hash of the signing certificate:

```apksigner verify --print-certs [filename.apk] | grep "5a7dd946a4b700c081a5bd375dbc8f0d11aa89d53832567ce5b8a92088e0e898"```

## RTK 外业助手（白标定制版）

本仓库是 [QField](https://github.com/opengisch/QField) v4.3.8 的白标定制版，应用名「RTK 外业助手」，包名 `cn.zpyzs.rtkapp`。

### 定制改动

| 类别 | 说明 |
|---|---|
| 中文化 | 界面简体中文（`i18n/qfield_zh.ts`），千寻/移动 NTRIP 预设 |
| NTRIP 客户端 | 内置 NTRIP 1/2 客户端，支持千寻 FindCM、中国移动 CORS、自定义账号；断线自动重连（5/10/20/40/60 秒退避） |
| 串口/蓝牙适配 | SparkFun RTK Facet/Express/Surveyor（经典蓝牙 SPP + BLE Nordic UART）；RTCM 回写接收机 |
| **内部设备 RTK** | **手机自带 GPS 软件 RTK 解算（RTKLIB demo5 b34L）**：任意 NTRIP 账号，GGA 上行，状态卡质量映射，采集质控复用 |
| 品牌化 | 应用名/图标/包名/启动页 |
| 在线底图 | NEWGIS 天地图/吉林一号/谷歌影像（服务端开关控制） |

### 构建

- 唯一构建方式：GitHub Actions（`lankafei1980/QField` fork，`.github/workflows/rtk-apk.yml`）
- 本机 aarch64 无法编译（Qt for Android + vcpkg QGIS 只有 x86_64 主机工具）
- 产物：`rtkapp-arm64` artifact（debug APK）+ Release `latest-cn`

### 文档

- 使用手册：[`docs/zh/rtk-quickstart.md`](docs/zh/rtk-quickstart.md)
- 验收清单：[`docs/zh/acceptance-checklist.md`](docs/zh/acceptance-checklist.md)
- 开发手册：[`BUILD.md`](BUILD.md)
