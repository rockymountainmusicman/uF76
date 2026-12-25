#pragma once
// User presets for the Umberfield plugins: a small bar with a preset list (factory presets, if the plugin has any, and your own),
// Save, Delete and previous / next. A user preset is the plugin's whole state, so anything the plugin saves in a session
// (for The Sculptor that includes the impulse responses themselves) is in the preset too.
// Files: Documents / Umberfield Presets / <plugin name> / <preset name>.ufxpreset  (plain XML, safe to copy between computers).
// Presets from when the maker was called uFx are in Documents / uFx Presets. They stay there and are listed too.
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
    static juce::File folderFor (const juce::String& plugin)    { return folderIn ("Umberfield Presets", plugin); }
    static juce::File oldFolderFor (const juce::String& plugin) { return folderIn ("uFx Presets", plugin); }

    // Where a preset with this name is saved. One that is already in the old folder is updated there, so no name is there twice.
    static juce::File fileFor (const juce::String& plugin, const juce::String& name)
    {
        const auto file = folderFor (plugin).getChildFile (name + ".ufxpreset");
        const auto old = oldFolderFor (plugin).getChildFile (name + ".ufxpreset");
        return ! file.existsAsFile() && old.existsAsFile() ? old : file;
    }

    static juce::Array<juce::File> list (const juce::String& plugin)
    {
        auto files = folderFor (plugin).findChildFiles (juce::File::findFiles, false, "*.ufxpreset");
        for (auto& f : oldFolderFor (plugin).findChildFiles (juce::File::findFiles, false, "*.ufxpreset"))
            if (! folderFor (plugin).getChildFile (f.getFileName()).existsAsFile()) files.add (f);
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
        return files;
    }

    static bool save (juce::AudioProcessor& p, const juce::String& plugin, const juce::File& file)
    {
        juce::MemoryBlock state;
        p.getStateInformation (state);
        juce::XmlElement root ("UFXPRESET");
        root.setAttribute ("plugin", plugin);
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
        if (xml->getStringAttribute ("plugin") != plugin)
            return file.getFileName() + " is a preset for " + xml->getStringAttribute ("plugin") + ", not " + plugin;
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
            if (! dir.isDirectory() && UserPresets::oldFolderFor (plugin).isDirectory()) dir = UserPresets::oldFolderFor (plugin);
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
