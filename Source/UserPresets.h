#pragma once
// User presets for the Umberfield plugins: a small bar with a preset list (factory presets, if the plugin has any, and your own),
// Save, Delete and previous / next. A user preset is the plugin's whole state, so anything the plugin saves in a session
// (for The Sculptor that includes the impulse responses themselves) is in the preset too.
// Files: Documents / Umberfield Presets / <plugin name> / <preset name>.ufxpreset  (plain XML, safe to copy between computers).
// Presets from when the maker was called uFx are in Documents / uFx Presets, and those of a renamed plugin in a folder with its earlier
// name. They stay there and are listed too.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace ufx
{
struct UserPresets
{
    static juce::File folderIn (const char* top, const juce::String& plugin)
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile (top).getChildFile (juce::File::createLegalFileName (plugin));
    }
    static juce::File folderFor (const juce::String& plugin) { return folderIn ("Umberfield Presets", plugin); }

    // The name a plugin's presets were filed under before it was renamed, or an empty string.
    static juce::String earlierName (const juce::String& plugin)
    {
        static const char* const renamed[][2] = { { "The Black and Blue", "uF76" }, { "The U-Tuner", "uFxTuner" },
                                                  { "The Unicycle", "The King" }, { "The Dual", "TheDarkOne" } };
        for (auto& r : renamed)
            if (plugin == r[0]) return r[1];
        return {};
    }

    // Every folder the presets can be in, the one for new presets first.
    static juce::Array<juce::File> foldersFor (const juce::String& plugin)
    {
        juce::Array<juce::File> dirs { folderFor (plugin), folderIn ("uFx Presets", plugin) };
        if (const auto was = earlierName (plugin); was.isNotEmpty())
        {
            dirs.add (folderIn ("Umberfield Presets", was));
            dirs.add (folderIn ("uFx Presets", was));
        }
        return dirs;
    }

    // Where a preset with this name is saved. One that is already in an older folder is updated there, so no name is there twice.
    static juce::File fileFor (const juce::String& plugin, const juce::String& name)
    {
        for (auto& dir : foldersFor (plugin))
            if (const auto file = dir.getChildFile (name + ".ufxpreset"); file.existsAsFile()) return file;
        return folderFor (plugin).getChildFile (name + ".ufxpreset");
    }

    static juce::Array<juce::File> list (const juce::String& plugin)
    {
        juce::Array<juce::File> files;
        for (auto& dir : foldersFor (plugin))
            for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.ufxpreset"))
                if (fileFor (plugin, f.getFileNameWithoutExtension()) == f) files.add (f);
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
        return files;
    }

    static bool save (juce::AudioProcessor& p, const juce::String& plugin, const juce::File& file)
    {
        juce::MemoryBlock state;
        p.getStateInformation (state);
        juce::XmlElement root ("UFXPRESET");
        // a preset in the folder of the plugin's earlier name keeps that name, so an older version still opens it
        const auto was = earlierName (plugin);
        root.setAttribute ("plugin", was.isNotEmpty() && file.getParentDirectory().getFileName() == was ? was : plugin);
        root.setAttribute ("version", 1);
        root.setAttribute ("saved", juce::Time::getCurrentTime().toISO8601 (true));
        root.createNewChildElement ("STATE")->addTextElement (state.toBase64Encoding());
        file.getParentDirectory().createDirectory();
        return root.writeTo (file);
    }

    // Returns an error message, or an empty string when the preset was loaded.
    static juce::String load (juce::AudioProcessor& p, const juce::String& plugin, const juce::File& file)
    {
        const auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr || ! xml->hasTagName ("UFXPRESET")) return "Not an Umberfield preset: " + file.getFileName();
        const auto madeFor = xml->getStringAttribute ("plugin");
        if (madeFor != plugin && (madeFor.isEmpty() || madeFor != earlierName (plugin)))
            return file.getFileName() + " is a preset for " + madeFor + ", not " + plugin;
        juce::MemoryBlock state;
        if (auto* s = xml->getChildByName ("STATE"); s == nullptr || ! state.fromBase64Encoding (s->getAllSubText().trim()))
            return "The preset file is damaged: " + file.getFileName();
        p.setStateInformation (state.getData(), (int) state.getSize());
        return {};
    }
};

class PresetBar : public juce::Component
{
public:
    // factoryNames / applyFactory: the plugin's built-in presets (optional).
    PresetBar (juce::AudioProcessor& proc, juce::String pluginName,
               juce::StringArray factory = {}, std::function<void (int)> applyFactoryPreset = {})
        : processor (proc), plugin (std::move (pluginName)), factoryNames (std::move (factory)), applyFactory (std::move (applyFactoryPreset))
    {
        box.setTextWhenNothingSelected ("Presets");
        box.setTooltip ("Factory presets and your own presets (Documents / Umberfield Presets / " + plugin + ")");
        box.onChange = [this] { chosen (box.getSelectedId()); };
        saveBtn.setTooltip ("Save the current settings as a preset of your own");
        saveBtn.onClick = [this] { askName(); };
        delBtn.setTooltip ("Delete the selected preset of your own");
        delBtn.onClick = [this] { askDelete(); };
        prevBtn.onClick = [this] { step (-1); };
        nextBtn.onClick = [this] { step (1); };
        prevBtn.setTooltip ("Previous preset");
        nextBtn.setTooltip ("Next preset");
        for (auto* c : { (juce::Component*) &box, (juce::Component*) &prevBtn, (juce::Component*) &nextBtn,
                         (juce::Component*) &saveBtn, (juce::Component*) &delBtn })
            addAndMakeVisible (c);
        refresh();
    }

    ~PresetBar() override
    {
        if (auto* w = dialog.getComponent()) delete w;
    }

    void refresh()
    {
        box.clear (juce::dontSendNotification);
        if (! factoryNames.isEmpty())
        {
            box.addSectionHeading ("Factory");
            for (int i = 0; i < factoryNames.size(); ++i) box.addItem (factoryNames[i], factoryBase + i);
        }
        userFiles = UserPresets::list (plugin);
        box.addSectionHeading ("Your presets");
        if (userFiles.isEmpty()) box.addItem ("(none yet: click Save)", noneId), box.setItemEnabled (noneId, false);
        for (int i = 0; i < userFiles.size(); ++i) box.addItem (userFiles[i].getFileNameWithoutExtension(), userBase + i);
        box.addSeparator();
        box.addItem ("Open the presets folder", folderId);
        if (currentName.isNotEmpty()) box.setText (currentName, juce::dontSendNotification);
        delBtn.setEnabled (currentUserIndex() >= 0);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int b = juce::jmin (64, r.getWidth() / 6);
        delBtn.setBounds (r.removeFromRight (b)); r.removeFromRight (4);
        saveBtn.setBounds (r.removeFromRight (b)); r.removeFromRight (6);
        nextBtn.setBounds (r.removeFromRight (r.getHeight())); r.removeFromRight (2);
        prevBtn.setBounds (r.removeFromRight (r.getHeight())); r.removeFromRight (4);
        box.setBounds (r);
    }

private:
    static constexpr int factoryBase = 1, userBase = 1000, folderId = 9999, noneId = 9998;

    int currentUserIndex() const
    {
        for (int i = 0; i < userFiles.size(); ++i)
            if (userFiles[i].getFileNameWithoutExtension() == currentName && currentIsUser) return i;
        return -1;
    }

    void chosen (int id)
    {
        if (id == 0) return;
        if (id == folderId)
        {
            auto dir = UserPresets::folderFor (plugin);
            for (auto& d : UserPresets::foldersFor (plugin))
                if (d.isDirectory()) { dir = d; break; }
            dir.createDirectory();
            dir.startAsProcess();
            box.setText (currentName, juce::dontSendNotification);
            return;
        }
        if (id >= userBase && id - userBase < userFiles.size())
        {
            const auto f = userFiles[id - userBase];
            const auto err = UserPresets::load (processor, plugin, f);
            if (err.isNotEmpty()) { showMessage ("Could not load the preset", err); return; }
            currentName = f.getFileNameWithoutExtension(); currentIsUser = true;
        }
        else if (id >= factoryBase && id - factoryBase < factoryNames.size())
        {
            if (applyFactory) applyFactory (id - factoryBase);
            currentName = factoryNames[id - factoryBase]; currentIsUser = false;
        }
        box.setText (currentName, juce::dontSendNotification);
        delBtn.setEnabled (currentUserIndex() >= 0);
    }

    void step (int dir)
    {
        juce::Array<int> ids;
        for (int i = 0; i < factoryNames.size(); ++i) ids.add (factoryBase + i);
        for (int i = 0; i < userFiles.size(); ++i) ids.add (userBase + i);
        if (ids.isEmpty()) return;
        int at = -1;
        for (int i = 0; i < ids.size(); ++i)
            if (box.getItemText (box.indexOfItemId (ids[i])) == currentName
                && (ids[i] >= userBase) == currentIsUser) at = i;
        const int next = at < 0 ? (dir > 0 ? 0 : ids.size() - 1) : (at + dir + ids.size()) % ids.size();
        chosen (ids[next]);
    }

    void askName()
    {
        if (dialog != nullptr) return;
        auto* w = new juce::AlertWindow ("Save preset", "Name for this preset (it goes to Documents / Umberfield Presets / " + plugin + ")",
                                         juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", currentIsUser ? currentName : juce::String(), "Name");
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog = w;
        juce::Component::SafePointer<PresetBar> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
        {
            if (safe == nullptr || result != 1) return;
            const auto name = juce::File::createLegalFileName (w->getTextEditorContents ("name").trim());
            if (name.isEmpty()) return;
            const auto file = UserPresets::fileFor (safe->plugin, name);
            if (! UserPresets::save (safe->processor, safe->plugin, file)) { safe->showMessage ("Could not save the preset", file.getFullPathName()); return; }
            safe->currentName = name; safe->currentIsUser = true;
            safe->refresh();
        }), true);
    }

    void askDelete()
    {
        const int i = currentUserIndex();
        if (i < 0 || dialog != nullptr) return;
        const auto f = userFiles[i];
        auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + f.getFileNameWithoutExtension() + "\"? It goes to the recycle bin.",
                                         juce::MessageBoxIconType::QuestionIcon, this);
        w->addButton ("Delete", 1);
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dialog = w;
        juce::Component::SafePointer<PresetBar> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, f] (int result)
        {
            if (safe == nullptr || result != 1) return;
            if (! f.moveToTrash()) f.deleteFile();
            safe->currentName = {}; safe->currentIsUser = false;
            safe->refresh();
        }), true);
    }

    void showMessage (const juce::String& title, const juce::String& text)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (title).withMessage (text).withButton ("OK").withAssociatedComponent (this),
                                      nullptr);
    }

    juce::AudioProcessor& processor;
    juce::String plugin;
    juce::StringArray factoryNames;
    std::function<void (int)> applyFactory;
    juce::Array<juce::File> userFiles;
    juce::String currentName;
    bool currentIsUser = false;
    juce::Component::SafePointer<juce::Component> dialog;

    juce::ComboBox box;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, delBtn { "Delete" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
}
