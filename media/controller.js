'use strict';

/*
 * JetBackup 5 security plugin - settings controller
 *
 * When the administrator selects this plugin under JetBackup > Security, JetBackup loads this
 * file and shows media/view.htm inside the Security settings form, below the
 * "Restore Infected Action" and "Lock Infected Action" fields.
 *
 * Controller names must start with "security" followed by the plugin id, for example
 * "securityHelloWorld". Additional controllers use the same name plus "_" and a suffix,
 * for example "securityHelloWorld_Extra". Controllers with other names are not loaded.
 *
 * Values available on $scope:
 *  - $scope.saveData.options : the plugin options sent when the administrator clicks Save.
 *                              Each key is passed to HelloWorld::setData().
 *  - $scope.details.options  : the options currently stored for this plugin
 *  - $scope.publicDir        : public URL of this plugin's media/ directory
 */
define(['app'], function(app) {

	/**
	 * Main controller of the plugin settings.
	 * Makes sure every option used by view.htm exists in saveData.options: a missing value is
	 * taken from the options stored for this plugin, or from the default below.
	 */
	app.controller("securityHelloWorld", ["$scope", function ($scope) {

		if(!$scope.saveData.options || Array.isArray($scope.saveData.options)) $scope.saveData.options = {};

		var stored = ($scope.details && $scope.details.options) ? $scope.details.options : {};

		var defaults = {
			scanner_path: '',
			scanner_args: '',
			script_group: ''
		};

		for(var key in defaults) {
			if($scope.saveData.options[key] !== undefined) continue;
			$scope.saveData.options[key] = stored[key] !== undefined ? stored[key] : defaults[key];
		}
	}]);

	/**
	 * Optional additional controller, included only to show the naming rule.
	 * Use it with ng-controller="securityHelloWorld_Extra" in view.htm, or delete it.
	 */
	app.controller("securityHelloWorld_Extra", ["$scope", function ($scope) {
	}]);
});
