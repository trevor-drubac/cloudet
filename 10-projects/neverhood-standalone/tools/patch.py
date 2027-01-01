#!/usr/bin/env python3
"""Adapts a clean ScummVM checkout for a one-game app. Usage: patch.py <scummvm folder>

Every replacement must match exactly once, so a ScummVM update that moves
something fails here and not silently in the game.
"""
import sys
root = sys.argv[1] + '/'

def sub(path, *pairs):
    text = open(root + path, encoding='utf-8').read()
    for old, new in pairs:
        assert text.count(old) == 1, '%s: found %d times: %s' % (path, text.count(old), old)
        text = text.replace(old, new)
    open(root + path, 'w', encoding='utf-8').write(text)

JAVA = 'backends/platform/android/org/scummvm/scummvm/ScummVMActivity.java'
sub(JAVA,
    # start the game, not the list of games
    ('''			args = new String[]{
				"ScummVM"
			};
''', '''			writeGameSettings();
			args = new String[]{
				"ScummVM",
				"neverhood"
			};
'''),
    # the game lives in the app's own folder: no storage permission to ask for
    ('''		protected String[] getAllStorageLocations() {
			if (Build''', '''		protected String[] getAllStorageLocations() {
			if (false && Build'''),
    ('''	private void updateAssetsToInternalMemory() {
''', '''	/** First start: describe the game. Later changes made in the menus are kept. */
	private void writeGameSettings() {
		try {
			byte[] now = new byte[(int) _configScummvmFile.length()];
			try (java.io.DataInputStream in = new java.io.DataInputStream(new FileInputStream(_configScummvmFile))) {
				in.readFully(now);
			}
			if (("\\n" + new String(now, "UTF-8")).contains("\\n[neverhood]")) return;
			try (FileOutputStream out = new FileOutputStream(_configScummvmFile, true)) {
				out.write(("\\n[neverhood]\\nengineid=neverhood\\ngameid=neverhood\\ndescription=The Neverhood\\npath="
					+ getIntent().getStringExtra("game") + "\\n").getBytes("UTF-8"));
			}
		} catch (IOException e) {
			Log.e(ScummVM.LOG_TAG, "Could not write the game settings", e);
		}
	}

	private void updateAssetsToInternalMemory() {
'''))

sub('backends/platform/android/options.cpp',
    # tap to click
    ('registerDefault("touch_mode_2d_games", "touchpad")', 'registerDefault("touch_mode_2d_games", "mouse")'),
    ('registerDefault("orientation_games", "auto")', 'registerDefault("orientation_games", "landscape")'))

# Back is Esc in the game (upstream: skips a part of a scene, and never opens the game's menu)
sub('backends/platform/android/android.cpp',
    ('	keymapperDefaultBindings->setDefaultBinding(Common::kStandardActionsKeymapName, Common::kStandardActionSkip, "AC_BACK");\n', ''),
    # phones close apps in the background: save every five minutes
    ('registerDefault("autosave_period", 0)', 'registerDefault("autosave_period", 300)'))
path = 'engines/neverhood/metaengine.cpp'
text = open(root + path).read()
old = '	act->addDefaultInputMapping("ESCAPE");\n'
assert text.count(old) == 3, path
open(root + path, 'w').write(text.replace(old, old + '	act->addDefaultInputMapping("AC_BACK");\n'))

# there is no list of games to return to
sub('engines/neverhood/metaengine.cpp', ('		(f == kSupportsReturnToLauncher) ||\n', ''))
# a notice about folders, for people who upgrade ScummVM
sub('base/main.cpp', ('&& !ConfMan.hasKey("android_saf_dialog_shown")', '&& false'))
sub('base/main.cpp', ('''			// Quit unless an error occurred, or Return to launcher was requested
			if (result.getCode() == Common::kNoError && !g_system->getEventManager()->shouldReturnToLauncher() &&
			    !g_system->hasFeature(OSystem::kFeatureNoQuit) && !ConfMan.getBool("gui_return_to_launcher_at_exit"))
				break;
''', '''			break;
'''), ('''			GUI::displayErrorDialog(result, _("Error running game:"));

			// Clear the active domain
''', '''			GUI::displayErrorDialog(result, _("Error running game:"));
			break;

			// Clear the active domain
'''))
print('patched', root)
