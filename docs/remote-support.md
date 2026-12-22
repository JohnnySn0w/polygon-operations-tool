# Send a diagnostic report

These instructions cover [Polygon Operations Tool beta 3](https://github.com/JohnnySn0w/polygon-operations-tool/releases/tag/v0.1.0-beta.3) with Device Configurator beta 22 on Windows and Ubuntu.

1. Reproduce the problem once and note the time and time zone. Avoid repeating an operation that writes to a device.
2. Return to the **Polygon Operations Tool** window. If it closed, reopen it. Leave Modbus closed if it crashed so the failed session remains the latest one.
3. Select **Kit → Diagnostics**. For a Modbus issue, choose **Include Modbus**. For other issues, choose **Save report**.

![Diagnostics screen with launcher-only and combined report options](screenshots/diagnostics.png)

4. Find the new **Polygon-support-…txt** file next to `Polygon.com`. If the app says **Logs folder**, use the location on screen. On Ubuntu, the default is `~/.local/share/Polygon/Operations Tool/Logs`.
5. Review the file for identifiers, paths and sensitive details. Send it privately with the tool name, what you clicked, what you expected and what happened. Avoid posting logs in a public issue.

If the report says **No Modbus log**, send the launcher report anyway. If support needs more history, open **Diagnostics → Activity log → Export diagnostics** inside Device Configurator. This separate export includes older sessions.

## If the window never opens

From the extracted kit folder, run `./Polygon.com --support` in Windows PowerShell or `sh polygon.sh --support` on Ubuntu. Use `--support-modbus` to include the most recent configurator log. If the launcher cannot run at all, look for `launcher.log` and `launcher.previous.log` under the local Logs folder.

- Windows — `%LOCALAPPDATA%\Polygon\Operations Tool\Logs`
- Ubuntu — `$XDG_DATA_HOME/Polygon/Operations Tool/Logs`, normally `~/.local/share/Polygon/Operations Tool/Logs`

The launcher keeps two logs of up to 512 KiB each. A combined report adds up to 512 KiB from the most recent Modbus session, which can be from another device. Keep the report private and remove your copy from a shared USB drive when done.
