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
    ('registerDefault("autosave_period", 0)', 'registerDefault("autosave_period", 300)'),
    ('setInt("autosave_period", 0)', 'setInt("autosave_period", 300)'))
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
# Damaged game files: upstream draws whatever an animation frame says, past the end of the
# picture, and crashes later. (The official big demo has such an animation, 40A0C034.)
sub('engines/neverhood/resource.cpp', ('''void AnimResource::draw(uint frameIndex,''', '''// Whether an RLE frame stays inside its own data and its declared size
static bool isFrameIntact(const byte *source, const byte *end, int width, int height) {
	for (int y = 0;;) {
		if (end - source < 4)
			return false;
		const int rows = (int16)READ_LE_UINT16(source), chunks = (int16)READ_LE_UINT16(source + 2);
		source += 4;
		if (rows <= 0)
			return true;
		y += rows;
		if (y > height || chunks < 0)
			return false;
		for (int i = 0; i < rows * chunks; i++) {
			if (end - source < 4)
				return false;
			const int skip = (int16)READ_LE_UINT16(source), copy = (int16)READ_LE_UINT16(source + 2);
			source += 4;
			if (skip < 0 || copy < 0 || skip + copy > width || end - source < copy)
				return false;
			source += copy;
		}
	}
}

void AnimResource::draw(uint frameIndex,'''),
('''	_height = frameInfo.drawOffset.height;
	if (_replEnabled''', '''	_height = frameInfo.drawOffset.height;
	if (frameInfo.spriteDataOffs >= _resourceHandle.size() - (uint32)(_spriteData - _resourceHandle.data())
			|| (_height - 1) * destPitch + _width > destSurface->h * destPitch
			|| !isFrameIntact(_currSpriteData, _resourceHandle.data() + _resourceHandle.size(), _width, _height)) {
		debug(1, "AnimResource::draw(%08X) skipped damaged frame %d", _fileHash, frameIndex);
		return;
	}
	if (_replEnabled'''))
# The save dialog returns a slot number, upstream used it as an index into the list of saves:
# the first save took the autosave's slot, and after deleting a save a new one could replace another.
sub('engines/neverhood/menumodule.h', ('	void setSavegameInfo(', '	void setSavegameSlot(const Common::String &description, int slot);\n	void setSavegameInfo('))
sub('engines/neverhood/menumodule.cpp',
    ('void MenuModule::setSavegameInfo(', '''void MenuModule::setSavegameSlot(const Common::String &description, int slot) {
	_savegameDescription = description;
	_savegameSlot = slot;
}

void MenuModule::setSavegameInfo('''),
    ('''				((MenuModule*)_parentModule)->setSavegameInfo(saveDesc,
					slot, slot >= saveCount);
''', '''				((MenuModule*)_parentModule)->setSavegameSlot(saveDesc, slot);
'''),
    ('		int saveCount = savegameList->size();\n', ''),
    ('''	if (doSave && doQuery && _savegameSlot >= 0) {
''', '''	bool overwrite = false;
	for (uint i = 0; i < _savegameList->size(); i++)
		overwrite |= (*_savegameList)[i].slotNum == _savegameSlot;
	if (doSave && doQuery && overwrite) {
'''),
    ('_savegameList->back().slotNum + 1 : 0;', '_savegameList->back().slotNum + 1 : 1;	// 0 is the autosave'))
# One tap skips the logos and the intro movie. Upstream needs the space bar, once for each of them.
sub('engines/neverhood/gamemodule.h', ('	bool _canRequestMainMenu;', '	bool _canRequestMainMenu;\n	bool _skipIntro = false;'))
sub('engines/neverhood/gamemodule.cpp',
    ('''void GameModule::handleMouseDown(int16 x, int16 y) {
''', '''void GameModule::handleMouseDown(int16 x, int16 y) {
	if (_moduleNum == 1500 && _childObject && !_prevChildObject) {
		_skipIntro = true;
		return;
	}
'''),
    ('''void GameModule::updateModule() {
''', '''void GameModule::updateModule() {
	if (_skipIntro) {
		_skipIntro = false;
		if (_moduleNum == 1500) {
			_vm->_screen->setSmackerDecoder(nullptr);
			_vm->_screen->clear();
			_canRequestMainMenu = true;
			createModule(1000, 0);
			return;
		}
	}
'''))
# ... and Back a logo
sub('engines/neverhood/modules/module1500.cpp', ('	case NM_KEYPRESS_SPACE:\n		_skip = true;', '	case NM_KEYPRESS_SPACE:\n	case NM_KEYPRESS_ESC:\n		_skip = true;'))
print('patched', root)
