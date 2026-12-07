# Dialogue Icons - ESPless

适用于 Fallout: New Vegas 1.4.0.525 和 Tale of Two Wastelands 的 xNVSE 对话图标插件源码。

## 编译

需要 Visual Studio 2026 Build Tools 的 C++ x86 工具和 Windows SDK。在仓库根目录运行

```powershell
powershell -File .\tools\build.ps1 -BuildOnly
```

脚本编译 Win32 Release、运行分类测试并检查 xNVSE 导出。输出位于 `build/Win32/Release/DialogueIcons.dll`。
