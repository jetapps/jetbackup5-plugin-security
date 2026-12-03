<?php
/*
*
* JetBackup @ package
* Created By Idan Ben-Ezra
*
* Copyrights @ JetApps
* https://www.jetapps.com
*
**/
/*
 * JetBackup 5 security plugin template.
 *
 * This example connects JetBackup to a command line malware scanner. Every place where a
 * real plugin talks to its own scanner is marked with "PLUG YOUR SCANNER HERE".
 *
 * The class name, the last namespace segment, the file name (src/<id>.inc) and the "id"
 * in config.ini must all be the same: JetBackup loads the class as
 * \JetBackup\Core\Security\<id>\<id>.
 */
namespace JetBackup\Core\Security\HelloWorld;

use JetBackup\Core\Data\ArrayData;
use JetBackup\Core\Entities\Util;
use JetBackup\Core\Exception\PluginException;
use JetBackup\Core\Exception\ValidationException;
use JetBackup\Core\IO\Shell;
use JetBackup\Core\Log\LogController;
use JetBackup\Core\Security\InfectedFile;
use JetBackup\Core\Security\Integration\Security;
use JetBackup\Core\User\User;
use JsonException;

defined( '__JETBACKUP__' ) or die( 'Restricted access' );

class HelloWorld implements Security {

	/*
	 * Option keys. The settings view (media/view.htm, saveData.options.<key>) and the
	 * manageSecurityPlugin API (options[<key>]=...) send these keys to setData().
	 */
	const string OPTION_SCANNER_PATH = 'scanner_path';
	const string OPTION_SCANNER_ARGS = 'scanner_args';
	const string OPTION_SCRIPT_GROUP = 'script_group';

	/*
	 * Exit codes of the example scanner command used by scanFile().
	 * This is a convention of this example, not of JetBackup: adapt it to your scanner.
	 */
	const int SCANNER_EXIT_CLEAN    = 0;
	const int SCANNER_EXIT_INFECTED = 1;

	private ArrayData $_options;
	private LogController $_logController;

	/**
	 * Creates the plugin instance.
	 *
	 * JetBackup creates the plugin without constructor arguments whenever it needs it, then
	 * calls setSerializedData() with the stored options and setLogController().
	 * Keep the constructor fast and free of side effects.
	 */
	public function __construct() {
		$this->_options = new ArrayData();
		$this->_logController = new LogController();
	}

	/**
	 * Connects the security product to JetBackup.
	 *
	 * Called when the administrator selects this plugin under JetBackup > Security and saves.
	 * JetBackup then calls scriptOwnership() and addIgnorePaths().
	 * Saving the settings again while this plugin is selected calls deactivate() and then
	 * activate() again, so this method must be safe to run more than once.
	 *
	 * What to do: configure your scanner so that, when it detects malware, it runs the
	 * JetBackup hook command /usr/local/jetapps/usr/bin/jetbackup5/security and writes the
	 * detection to its standard input (see parseData()).
	 *
	 * @return void
	 * @throws PluginException when the integration cannot be activated; the message is shown to the administrator.
	 */
	public function activate():void {
		if(!$this->_isScannerExecutable()) throw new PluginException("Scanner binary \"{$this->getScannerPath()}\" not found or not executable");

		// PLUG YOUR SCANNER HERE: register the hook command in your scanner and throw a
		// PluginException if that fails.
	}

	/**
	 * Disconnects the security product from JetBackup.
	 *
	 * Called when the administrator selects another security plugin or "Disabled" and saves,
	 * and before activate() when the settings of this plugin are saved again.
	 * A security plugin cannot be disabled or uninstalled while it is the selected one, so
	 * this is where the integration must be removed.
	 *
	 * What to do: undo everything activate() did. Must be safe to run more than once.
	 *
	 * @return void
	 * @throws PluginException when the integration cannot be removed; the message is shown to the administrator.
	 */
	public function deactivate():void {
		// PLUG YOUR SCANNER HERE: remove the hook command that activate() registered.
	}

	/**
	 * Tells the security product to ignore the given directories.
	 *
	 * Called with JetBackup's workspace directory after activate(), and with the new
	 * directory when the administrator changes the workspace path in the General Settings.
	 * JetBackup downloads copies of reported files from backups into its workspace to scan
	 * them, so the scanner should not quarantine or report files there. scanFile() is still
	 * called for files in this directory, so an explicit scan must not skip them.
	 * Store the list in the scanner itself, not in the plugin options.
	 *
	 * @param string[] $paths absolute directory paths
	 *
	 * @return void
	 */
	public function addIgnorePaths(array $paths):void {
		// PLUG YOUR SCANNER HERE: add every path in $paths to the scanner ignore list.
	}

	/**
	 * Removes directories that were added with addIgnorePaths().
	 *
	 * Called with the workspace directory before deactivate(), and with the old directory
	 * when the administrator changes the workspace path in the General Settings.
	 *
	 * @param string[] $paths absolute directory paths
	 *
	 * @return void
	 */
	public function removeIgnorePaths(array $paths):void {
		// PLUG YOUR SCANNER HERE: remove every path in $paths from the scanner ignore list.
	}

	/**
	 * Scans one file and tells whether it is clean.
	 *
	 * Called while JetBackup handles a reported infected file and "Restore Infected Action"
	 * or "Lock Infected Action" is enabled. JetBackup checks the account's backups from the
	 * newest to the oldest: it downloads the backup copy of the file to a temporary path and
	 * calls scanFile() on it. The first clean copy is restored and/or its backup is locked.
	 *
	 * Return true when the file is CLEAN and false when it is INFECTED.
	 *
	 * @param string $file absolute path of the temporary copy to scan
	 *
	 * @return bool true = clean, false = infected
	 * @throws PluginException when the file could not be scanned; JetBackup logs the message
	 *                         and continues with the next backup. Use PluginException for all
	 *                         scan errors.
	 */
	public function scanFile(string $file):bool {

		if(!$this->_isScannerExecutable()) throw new PluginException("Scanner binary \"{$this->getScannerPath()}\" not found or not executable");

		// PLUG YOUR SCANNER HERE: replace the command and the exit code mapping with your scanner's.
		// Quote every argument with escapeshellarg().
		$cmd = escapeshellarg($this->getScannerPath());
		foreach($this->_getScannerArgsList() as $arg) $cmd .= ' ' . escapeshellarg($arg);
		$cmd .= ' ' . escapeshellarg($file);

		$code = Shell::exec($cmd, $output, $error);

		if($code == self::SCANNER_EXIT_CLEAN) return true;
		if($code == self::SCANNER_EXIT_INFECTED) return false;

		throw new PluginException("Scanner failed scanning \"$file\" (exit code $code). Error: $error");
	}

	/**
	 * Converts the data sent by the security product into a list of infected files.
	 *
	 * Called when the scanner runs the JetBackup hook command
	 * /usr/local/jetapps/usr/bin/jetbackup5/security. Every returned file is queued for
	 * handling according to the JetBackup > Security settings. Files of accounts that
	 * JetBackup does not know are skipped.
	 *
	 * Send the data on standard input as a single JSON line, without command line arguments.
	 * $stdin holds that line. This example accepts one object or a list of objects:
	 *   {"account":"bob","file":"/home/bob/public_html/x.php"}
	 *   [{"account":"bob","file":"/home/bob/a.php"},{"account":"amy","file":"/home/amy/b.php"}]
	 *
	 * Good practice: validate everything you receive. This example skips paths that are not
	 * absolute, that contain "." or ".." segments, or that are not inside the account's home
	 * directory.
	 *
	 * @param array $args command line arguments of the hook command (not used by this example)
	 * @param string $stdin the line received on standard input
	 *
	 * @return InfectedFile[] objects implementing \JetBackup\Core\Security\Integration\InfectedFile
	 * @throws PluginException when the data cannot be parsed; the hook command prints the message
	 *                         and exits with code 1. An empty list also makes it exit with code 1.
	 */
	public function parseData(array $args, string $stdin):array {

		// PLUG YOUR SCANNER HERE: parse the format your scanner writes to the hook command.
		$stdin = trim($stdin);
		if(!$stdin) throw new PluginException("No data received on STDIN");

		try {
			$data = Util::jsonDecode($stdin, true);
		} catch(JsonException $e) {
			throw new PluginException("Invalid JSON received on STDIN. Error: " . $e->getMessage());
		}

		if(!is_array($data)) throw new PluginException("Invalid data received on STDIN");
		if(isset($data['file']) || isset($data['account'])) $data = [$data];

		$infectedFiles = [];

		foreach($data as $row) {
			if(!is_array($row) || !isset($row['account']) || !isset($row['file']) || !is_string($row['account']) || !is_string($row['file']))
				throw new PluginException("Each record must contain \"account\" and \"file\" strings");

			$account = trim($row['account']);
			$file = $row['file'];

			if(!$account || !$file) continue;

			if(!str_starts_with($file, '/') || preg_match("#(^|/)\.{1,2}(/|$)#", $file)) {
				$this->getLogController()->logError("[HelloWorld] Skipping invalid path \"$file\"");
				continue;
			}

			$user = User::loadByUsername($account);
			if(!$user->getId()) {
				$this->getLogController()->logError("[HelloWorld] Skipping unknown account \"$account\"");
				continue;
			}

			$homedir = rtrim($user->getHomeDir(), '/');
			if(!$homedir || !str_starts_with($file, $homedir . '/')) {
				$this->getLogController()->logError("[HelloWorld] Skipping \"$file\": not inside the home directory of \"$account\"");
				continue;
			}

			$infectedFile = new InfectedFile();
			$infectedFile->setAccount($account);
			$infectedFile->setFile($file);
			$infectedFiles[] = $infectedFile;
		}

		return $infectedFiles;
	}

	/**
	 * Returns the system group that is allowed to run the JetBackup hook command.
	 *
	 * Called after activate(). Return the group your scanner runs its hooks as, or null if
	 * the scanner runs them as root. Return an existing group, and keep it limited to the
	 * scanner (this example checks the group in validateFields()).
	 *
	 * @return string|null group name, or null if not needed
	 */
	public function scriptOwnership():string|null {
		return $this->getScriptGroup() ?: null;
	}

	/**
	 * Sets the log the plugin writes to.
	 *
	 * Called after the plugin is created, and again while a reported file is handled so that
	 * messages written by scanFile() appear in that job's log.
	 *
	 * @param LogController $logController
	 *
	 * @return void
	 */
	public function setLogController(LogController $logController):void { $this->_logController = $logController; }

	/**
	 * Returns the log set by setLogController().
	 *
	 * Write to it with logMessage(), logDebug(), logWarning() or logError().
	 *
	 * @return LogController
	 */
	public function getLogController():LogController { return $this->_logController; }

	/**
	 * Validates the current options.
	 *
	 * Called when the administrator saves the settings of this plugin, after setData() and
	 * before activate().
	 *
	 * @return void
	 * @throws ValidationException with the message shown to the administrator; nothing is saved.
	 */
	public function validateFields():void {
		$path = $this->getScannerPath();
		if(!$path) throw new ValidationException("You must provide the scanner binary path");
		if(!str_starts_with($path, '/')) throw new ValidationException("The scanner binary path must be an absolute path");
		if(!$this->_isScannerExecutable()) throw new ValidationException("The scanner binary \"$path\" was not found or is not executable");

		$group = $this->getScriptGroup();
		if($group) {
			if(!preg_match("/^[a-zA-Z_][a-zA-Z0-9_.-]*$/", $group)) throw new ValidationException("Invalid hook group name provided");
			if(Shell::exec('getent group ' . escapeshellarg($group))) throw new ValidationException("The group \"$group\" does not exist on this server");
		}
	}

	/**
	 * Sets options from an object.
	 *
	 * Called by setSerializedData() when the plugin is loaded, and with the posted options
	 * when the administrator saves the settings. Only the keys that are present are changed.
	 * Posted values may arrive as strings, so cast them.
	 *
	 * @param object $data object with option keys
	 *
	 * @return void
	 */
	public function setData(object $data):void {
		if(isset($data->{self::OPTION_SCANNER_PATH})) $this->setScannerPath((string) $data->{self::OPTION_SCANNER_PATH});
		if(isset($data->{self::OPTION_SCANNER_ARGS})) $this->setScannerArgs((string) $data->{self::OPTION_SCANNER_ARGS});
		if(isset($data->{self::OPTION_SCRIPT_GROUP})) $this->setScriptGroup((string) $data->{self::OPTION_SCRIPT_GROUP});
	}

	/**
	 * Returns the options as an array.
	 *
	 * Used to fill the settings form and in API responses. The options are visible to
	 * administrators, so do not keep passwords or keys in them.
	 *
	 * @return array
	 */
	public function getData():array { return $this->_options->getData(); }

	/**
	 * Restores the options from their stored form.
	 *
	 * Called every time the plugin is loaded. The string is empty right after installation.
	 *
	 * @param string $data JSON produced by getSerializedData(), or an empty string
	 *
	 * @return void
	 * @throws JsonException when the string is not valid JSON
	 */
	public function setSerializedData(string $data):void {
		if(!$data) return;
		$decoded = Util::jsonDecode($data);
		// An empty option list may be stored as "[]", which decodes to an array, not an object
		if(is_object($decoded)) $this->setData($decoded);
	}

	/**
	 * Returns the options in the form that JetBackup stores.
	 *
	 * Called after the administrator saves the settings and after routineTasks().
	 * The result is passed back to setSerializedData() the next time the plugin is loaded.
	 *
	 * @return string JSON object
	 * @throws JsonException
	 */
	public function getSerializedData():string { return Util::jsonEncode((object) $this->getData()); }

	/**
	 * Returns the option keys that hold secret values.
	 *
	 * Required by the plugin interface. Security plugins do not use this list; return an
	 * empty array.
	 *
	 * @return string[]
	 */
	public function protectedFields():array { return []; }

	/**
	 * Runs periodic maintenance.
	 *
	 * Called every hour for every installed and enabled security plugin, also when it is not
	 * the selected one. Option changes made here are saved afterwards. Exceptions are logged.
	 *
	 * @return void
	 */
	public function routineTasks():void {
		// PLUG YOUR SCANNER HERE: optional, for example check that the hook registered by
		// activate() still exists.
	}

	/**
	 * Sets the scanner binary path option.
	 *
	 * @param string $path absolute path of the scanner binary
	 *
	 * @return void
	 */
	public function setScannerPath(string $path):void { $this->_options->set(self::OPTION_SCANNER_PATH, trim($path)); }

	/**
	 * Returns the scanner binary path option.
	 *
	 * @return string absolute path of the scanner binary ('' when not set)
	 */
	public function getScannerPath():string { return (string) $this->_options->get(self::OPTION_SCANNER_PATH); }

	/**
	 * Sets the extra scanner arguments option.
	 *
	 * @param string $args extra scanner arguments, separated by spaces
	 *
	 * @return void
	 */
	public function setScannerArgs(string $args):void { $this->_options->set(self::OPTION_SCANNER_ARGS, trim($args)); }

	/**
	 * Returns the extra scanner arguments option.
	 *
	 * @return string extra scanner arguments, separated by spaces ('' when not set)
	 */
	public function getScannerArgs():string { return (string) $this->_options->get(self::OPTION_SCANNER_ARGS); }

	/**
	 * Sets the hook group option returned by scriptOwnership().
	 *
	 * @param string $group system group allowed to run the hook command ('' when not needed)
	 *
	 * @return void
	 */
	public function setScriptGroup(string $group):void { $this->_options->set(self::OPTION_SCRIPT_GROUP, trim($group)); }

	/**
	 * Returns the hook group option.
	 *
	 * @return string system group allowed to run the hook command ('' when not set)
	 */
	public function getScriptGroup():string { return (string) $this->_options->get(self::OPTION_SCRIPT_GROUP); }

	/**
	 * Splits the extra scanner arguments option on whitespace.
	 *
	 * @return string[]
	 */
	private function _getScannerArgsList():array {
		$args = $this->getScannerArgs();
		if(!$args) return [];
		return preg_split("/\s+/", $args, -1, PREG_SPLIT_NO_EMPTY);
	}

	/**
	 * Checks that the scanner binary path points to an executable file.
	 *
	 * @return bool
	 */
	private function _isScannerExecutable():bool {
		$path = $this->getScannerPath();
		return $path && is_file($path) && is_executable($path);
	}
}
