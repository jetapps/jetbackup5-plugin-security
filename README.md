This template targets the JetBackup version named by the git tag you are viewing. Use the tag that matches your installed JetBackup version.

# JetBackup 5 - Security plugin template (HelloWorld)

A security plugin connects JetBackup to a malware scanner. When the scanner detects an
infected file, it runs the JetBackup hook command. JetBackup then looks for the newest
backup that holds a clean copy of the file (checked with the plugin's scanner) and,
depending on the settings under JetBackup > Security, restores that copy and/or locks
that backup.

This template is a working example that wraps a command line scanner. Every place where a
real plugin has to talk to its own scanner is marked `PLUG YOUR SCANNER HERE` in
`src/HelloWorld.inc`.

## Package layout

```
config.ini                       plugin metadata (required)
src/HelloWorld.inc               plugin class; the file name is <id>.inc (required)
src/Events/<Event>_<method>      event scripts (optional)
media/view.htm                   settings fields (required)
media/controller.js              settings controller, AngularJS (required)
media/*                          other public files, for example images (optional)
lang/<code>.json                 translations of the settings view (optional)
scripts/install                  runs on first install (optional)
scripts/update                   runs on update (optional)
scripts/uninstall                optional, see "Lifecycle scripts"
```

The package is refused if `config.ini`, `src/<id>.inc`, `media/view.htm` or
`media/controller.js` is missing.

### Language files

Name each file after the language code, for example `lang/en.json`. File names may contain
only letters, digits and `-` before `.json`; other files (for example `en_US.json`) are
skipped. Keys are the English text passed to `lang.t("...")` in `view.htm`, values are the
translations. JSON files cannot contain comments.

## config.ini

Lines starting with `;` or `#` are comments. An unquoted value ends at the first `;` or `#`,
so put values that contain them in double quotes. `[sections]` are ignored.

| Key | Required | Description |
|---|---|---|
| `id` | yes | Unique plugin code: letters and digits, at least 2 characters, starting with a letter. Must be the same as the file name `src/<id>.inc`, the class name and the last namespace segment. |
| `name` | yes | Name shown in the JetBackup interface. |
| `description` | yes | Short description of the plugin. |
| `version` | yes | Plugin version in the form `X.Y.Z` or `X.Y.Z-N`. A package with a lower version than the installed one is refused. |
| `author` | yes | Plugin author. |
| `type` | yes | `destination`, `notification`, `security` or `addon`; here `security`. |
| `min_version` | no | Lowest JetBackup version the plugin can be installed on. |
| `experimental` | no | Message that marks the plugin as experimental. |
| `menu_icon` | no | Plugin icon. |

## Build and install

`config.ini` must be at the root of the zip file, not inside a folder.

```bash
cd jetbackup5-plugin-security
zip -r /usr/local/jetapps/tmp/jetbackup5/plugins/HelloWorld.zip config.ini src media lang scripts
jetbackup5api -F installPlugin -D "package_name=HelloWorld.zip&disabled=0"
```

* `installPlugin` with `package_name` installs a zip file from
  `/usr/local/jetapps/tmp/jetbackup5/plugins/`.
* A newly installed plugin is disabled unless you pass `disabled=0`. To enable it later:
  `jetbackup5api -F managePlugin -D "_id=<plugin id>&disabled=0"`.
* Installing a package with the same `id` again updates the plugin and runs
  `scripts/update`.

Only enabled security plugins are listed under JetBackup > Security. Select the plugin
there and click Save, or use the API:

```bash
jetbackup5api -F listPlugins
jetbackup5api -F manageSecurityPlugin -D "plugin=<plugin id>&restore=1&lock=1&options[scanner_path]=/path/to/scanner"
```

Calling `manageSecurityPlugin` without `plugin` turns the security feature off.

## Plugin class

The class implements `\JetBackup\Core\Security\Integration\Security`, which extends
`\JetBackup\Core\Plugin\Integration\Plugin`. JetBackup creates it without constructor
arguments, then calls `setSerializedData()` with the stored options (an empty string right
after installation) and `setLogController()`.

### When JetBackup calls each method

| Event | Methods, in order |
|---|---|
| The administrator selects the plugin and saves | `setData()` -> `validateFields()` -> `activate()` -> `scriptOwnership()` -> `addIgnorePaths()` -> `getSerializedData()` |
| The administrator saves the settings again while the plugin is selected | `removeIgnorePaths()` -> `deactivate()`, then the same steps as above from `activate()` |
| The administrator selects another plugin or "Disabled" | `removeIgnorePaths()` -> `deactivate()` |
| The administrator changes the workspace path in the General Settings | `removeIgnorePaths()` (old path) -> `addIgnorePaths()` (new path) |
| The scanner runs the hook command | `parseData()`; every returned file is queued |
| A queued file is handled and restore or lock is enabled | `setLogController()` -> `scanFile()` for each backup copy, newest first |
| Every hour, for every enabled security plugin | `routineTasks()` -> `getSerializedData()` |
| The settings form or the API shows the plugin | `getData()` |

### Method notes

Full descriptions are in the docblocks of `src/HelloWorld.inc`.

* `activate()` / `deactivate()` - register and remove the scanner hook. Both must be safe to
  run more than once. Throw `PluginException` on failure. A security plugin cannot be
  disabled or uninstalled while it is the selected one, so remove the integration in
  `deactivate()`.
* `scanFile(string $file): bool` - return **true when the file is clean** and false when it
  is infected. `$file` is a temporary copy of the file from a backup. Throw
  `PluginException` when the file cannot be scanned; JetBackup logs it and continues with
  the next backup.
* `parseData(array $args, string $stdin): array` - return objects implementing
  `\JetBackup\Core\Security\Integration\InfectedFile`. The class
  `\JetBackup\Core\Security\InfectedFile` (`setAccount()`, `setFile()`) can be used directly.
  The account must be the username of an account known to JetBackup, and the file must be an
  absolute path inside that account's home directory. Always validate the data you receive.
* `scriptOwnership(): ?string` - the system group that is allowed to run the JetBackup hook
  command (the group your scanner runs its hooks as); return null if not needed.
* `addIgnorePaths(array)` / `removeIgnorePaths(array)` - JetBackup downloads copies of
  reported files into its workspace to scan them; tell the scanner not to quarantine or
  report files there.
* `validateFields()` - throw `ValidationException` with a message for the administrator.
* `setData(object)` / `getData(): array` - set and return the options. Posted values may
  arrive as strings. The options are visible to administrators; do not keep passwords or
  keys in them.
* `setSerializedData(string)` / `getSerializedData(): string` - restore and return the
  stored form of the options. Handle an empty string.
* `protectedFields(): array` - not used by security plugins; return an empty array.
* `routineTasks()` - hourly maintenance; exceptions are logged.
* `setLogController()` / `getLogController()` - write with `logMessage()`, `logDebug()`,
  `logWarning()` or `logError()`. Messages written while a queued file is handled appear in
  that job's log.

### Hook command (scanner -> JetBackup)

Configure the scanner to run `/usr/local/jetapps/usr/bin/jetbackup5/security` when it
detects malware. Send the data on standard input as a single JSON line, without command
line arguments. The example `parseData()` accepts one object or a list of objects:

```bash
echo '{"account":"bob","file":"/home/bob/public_html/x.php"}' | /usr/local/jetapps/usr/bin/jetbackup5/security
```

The command exits with code 0 when the files were queued, and with code 1 and a message on
STDERR otherwise.

## Settings view (media/)

When the plugin is selected under JetBackup > Security:

1. `media/controller.js` is loaded. Controller names must be `security<id>`, or
   `security<id>_<suffix>` for additional controllers (here `securityHelloWorld` and
   `securityHelloWorld_Extra`). Controllers with other names are not loaded.
2. `media/view.htm` is shown inside the Security settings form, below the
   "Restore Infected Action" and "Lock Infected Action" fields. Do not add a form, a title
   or a Save button.
3. The Save button sends the plugin options to `manageSecurityPlugin`. Bind every field to
   `saveData.options.<key>`; `setData()` receives the same keys. `details.options` holds the
   options currently stored for the plugin.

## Event scripts (src/Events)

Name each script `<Event>_<method>`, for example `Backup_onStart`,
`Security_onFileRestored` or `Security_onBackupLocked`. Scripts of every installed and
enabled plugin run as root with the arguments listed in the example scripts. A non-zero
exit code is reported as an error.

## Lifecycle scripts (scripts/)

The scripts run as root. A non-zero exit code from `install` or `update` aborts the
operation and shows STDERR.

| Script | When | Arguments |
|---|---|---|
| `install` | first install, after the package files are in place | `<new version>` |
| `update` | installing over an installed copy, after the package files are in place | `<new version> <previous version>` |
| `uninstall` | uninstall | `<installed version>` |

Do not rely on `scripts/uninstall` for required cleanup.

## Changes from the previous version of this template

* `min_version` is set to the JetBackup version of this tag.
* Controller names must be `security<id>` / `security<id>_<suffix>`. The previous
  `addonHelloWorld` controller is not loaded on the Security page.
* The settings view no longer has its own form, title and Save button; it is shown inside
  the Security settings form.
* The event script `BackupEventListener_onStart` was renamed to `Backup_onStart`; the old
  name is not recognized.
* Use `lang/en.json`; `en_US.json` is not recognized.
* All methods are implemented. The previous class had empty methods, which fail when
  JetBackup calls a method that must return a value.
* `setSerializedData()` handles the empty string passed right after installation.
* `scanFile()` returns true when the file is **clean**.
* `parseData()` returns `\JetBackup\Core\Security\InfectedFile` objects.
* The `update` script receives the new version first and the previous version second.
