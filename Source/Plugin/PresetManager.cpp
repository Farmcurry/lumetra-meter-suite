#include "PresetManager.h"
#include "Parameters.h"

namespace lumetra
{
namespace
{
    struct FactoryPreset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values; // plain (unnormalised) values
    };

    const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> list =
        {
            { "EBU R128 Broadcast",  { { ids::target, choice::ebu },       { ids::tpLimit, -1.0f }, { ids::histSpan, choice::m1 } } },
            { "ATSC A/85 Broadcast", { { ids::target, choice::atsc },      { ids::tpLimit, -2.0f }, { ids::histSpan, choice::m1 } } },
            { "Streaming -14 LUFS",  { { ids::target, choice::streaming }, { ids::tpLimit, -1.0f }, { ids::histSpan, choice::m5 } } },
            { "Podcast -16 LUFS",    { { ids::target, choice::podcast },   { ids::tpLimit, -1.0f }, { ids::gatingMode, choice::dialogue } } },
            { "Dialogue Check",      { { ids::target, choice::ebu },       { ids::gatingMode, choice::dialogue }, { ids::fftChannel, choice::mid } } },
            { "Mastering",           { { ids::target, choice::streaming }, { ids::histScale, choice::absolute }, { ids::histSpan, choice::m10 },
                                       { ids::fftSize, 3 }, { ids::rtaAvg, 2 }, { ids::meterScale, choice::linear }, { ids::tpMode, 1 } } },
            { "TV Wall (Large Text)",{ { ids::tvMode, 1 }, { ids::fps, 1 }, { ids::histSpan, choice::m5 } } },
        };
        return list;
    }
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, StateController& sc)
    : apvts (s), state (sc)
{
    refresh();
}

juce::File PresetManager::getUserFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Lumetra").getChildFile ("Meter Suite").getChildFile ("Presets");
}

void PresetManager::refresh()
{
    presets.clear();
    for (auto& f : factoryPresets())
        presets.add ({ f.name, true, {} });

    auto folder = getUserFolder();
    if (folder.isDirectory())
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
        files.sort();
        for (auto& f : files)
            presets.add ({ f.getFileNameWithoutExtension(), false, f });
    }
}

int PresetManager::getCurrentIndex() const
{
    const auto name = getCurrentName();
    for (int i = 0; i < presets.size(); ++i)
        if (presets[i].name == name)
            return i;
    return -1;
}

juce::String PresetManager::getCurrentName() const
{
    return apvts.state.getProperty (layoutIds::presetName, "").toString();
}

juce::ValueTree PresetManager::buildFactoryPreset (int index) const
{
    auto tree = state.createDefaultState();
    for (auto& [id, value] : factoryPresets()[(size_t) index].values)
    {
        auto node = tree.getChildWithProperty ("id", juce::String (id));
        if (node.isValid())
            node.setProperty ("value", value, nullptr);
    }
    return tree;
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()))
        return;

    const auto& p = presets.getReference (index);
    juce::ValueTree tree;

    if (p.factory)
    {
        tree = buildFactoryPreset (index);
    }
    else if (auto xml = juce::XmlDocument::parse (p.file))
    {
        tree = juce::ValueTree::fromXml (*xml);
    }

    if (tree.isValid())
    {
        state.applyState (tree, "Load preset " + p.name);
        apvts.state.setProperty (layoutIds::presetName, p.name, &state.getUndoManager());
    }
}

void PresetManager::step (int delta)
{
    if (presets.isEmpty())
        return;
    const int current = getCurrentIndex();
    const int n = presets.size();
    load (current < 0 ? (delta > 0 ? 0 : n - 1) : ((current + delta) % n + n) % n);
}

bool PresetManager::saveAs (const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty())
        return false;

    auto folder = getUserFolder();
    folder.createDirectory();

    auto tree = state.captureState();
    tree.setProperty (layoutIds::presetName, name, nullptr);
    auto layout = tree.getChildWithName (layoutIds::layout);
    if (layout.isValid())
    {
        layout.removeProperty (layoutIds::editorW, nullptr); // presets don't resize the window
        layout.removeProperty (layoutIds::editorH, nullptr);
    }

    std::unique_ptr<juce::XmlElement> xml (tree.createXml());
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + extension)))
        return false;

    apvts.state.setProperty (layoutIds::presetName, name, nullptr);
    refresh();
    return true;
}

bool PresetManager::overwriteCurrent()
{
    const int i = getCurrentIndex();
    if (i < 0 || presets[i].factory)
        return false;
    return saveAs (presets[i].name);
}

bool PresetManager::deleteCurrent()
{
    const int i = getCurrentIndex();
    if (i < 0 || presets[i].factory)
        return false;
    const bool ok = presets[i].file.deleteFile();
    apvts.state.setProperty (layoutIds::presetName, "", nullptr);
    refresh();
    return ok;
}
} // namespace lumetra
