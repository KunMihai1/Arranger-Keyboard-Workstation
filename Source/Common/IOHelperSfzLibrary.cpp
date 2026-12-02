/*
  ==============================================================================

    IOHelperSfzLibrary.cpp
    SFZLibraryIOHelper: the SFZ library, its per-style instrument mappings and drum kits
    <-> SFZLibrary.json. Split from IOHelper.cpp (800-line cap, ADR-003).

  ==============================================================================
*/

#include "IOHelper.h"

#include "PersistedKeys.h"

void SFZLibraryIOHelper::saveToFile(const juce::File& file, const SFZLibraryData& data)
{
    auto* rootObj = new juce::DynamicObject();
    juce::var rootVar(rootObj);

    juce::Array<juce::var> libraryArray;
    for (const auto& entry : data.library)
    {
        auto* entryObj = new juce::DynamicObject();
        entryObj->setProperty(SfzLibraryJsonKeys::id, entry.id);
        entryObj->setProperty(SfzLibraryJsonKeys::name, entry.name);
        entryObj->setProperty(SfzLibraryJsonKeys::sfzPath, entry.sfzPath);
        libraryArray.add(juce::var(entryObj));
    }
    rootObj->setProperty(SfzLibraryJsonKeys::library, libraryArray);

    auto* mappingsObj = new juce::DynamicObject();
    for (const auto& [styleId, instruments] : data.styleMappings)
    {
        auto* instObj = new juce::DynamicObject();
        for (const auto& [instNum, entryId] : instruments)
        {
            instObj->setProperty(juce::String(instNum), entryId);
        }
        mappingsObj->setProperty(styleId, juce::var(instObj));
    }
    rootObj->setProperty(SfzLibraryJsonKeys::styleMappings, juce::var(mappingsObj));

    auto* drumKitsObj = new juce::DynamicObject();
    for (const auto& [styleId, entryId] : data.styleDrumKits)
        drumKitsObj->setProperty(styleId, entryId);
    rootObj->setProperty(SfzLibraryJsonKeys::styleDrumKits, juce::var(drumKitsObj));

    juce::String jsonString = juce::JSON::toString(rootVar);
    file.getParentDirectory().createDirectory();
    file.replaceWithText(jsonString);
}

void SFZLibraryIOHelper::loadFromFile(const juce::File& file, SFZLibraryData& data)
{
    data.library.clear();
    data.styleMappings.clear();
    data.styleDrumKits.clear();

    if (!file.existsAsFile())
        return;

    juce::String jsonString = file.loadFileAsString();
    juce::var jsonVar = juce::JSON::parse(jsonString);

    if (!jsonVar.isObject())
        return;

    auto* rootObj = jsonVar.getDynamicObject();
    if (!rootObj)
        return;

    if (rootObj->hasProperty(SfzLibraryJsonKeys::library))
    {
        auto libraryVar = rootObj->getProperty(SfzLibraryJsonKeys::library);
        if (libraryVar.isArray())
        {
            auto* libraryArray = libraryVar.getArray();
            for (const auto& entryVar : *libraryArray)
            {
                if (auto* entryObj = entryVar.getDynamicObject())
                {
                    SFZLibraryEntry entry;
                    entry.id = entryObj->getProperty(SfzLibraryJsonKeys::id).toString();
                    entry.name = entryObj->getProperty(SfzLibraryJsonKeys::name).toString();
                    entry.sfzPath = entryObj->getProperty(SfzLibraryJsonKeys::sfzPath).toString();
                    data.library.push_back(entry);
                }
            }
        }
    }

    if (rootObj->hasProperty(SfzLibraryJsonKeys::styleMappings))
    {
        auto mappingsVar = rootObj->getProperty(SfzLibraryJsonKeys::styleMappings);
        if (auto* mappingsObj = mappingsVar.getDynamicObject())
        {
            for (auto& stylePair : mappingsObj->getProperties())
            {
                juce::String styleId = stylePair.name.toString();
                if (auto* instObj = stylePair.value.getDynamicObject())
                {
                    for (auto& instPair : instObj->getProperties())
                    {
                        int instNum = instPair.name.toString().getIntValue();
                        juce::String entryId = instPair.value.toString();
                        data.styleMappings[styleId][instNum] = entryId;
                    }
                }
            }
        }
    }

    // Absent in files saved before drum kits existed: those load with none.
    if (auto* drumKitsObj = rootObj->getProperty(SfzLibraryJsonKeys::styleDrumKits).getDynamicObject())
        for (auto& kitPair : drumKitsObj->getProperties())
            data.styleDrumKits[kitPair.name.toString()] = kitPair.value.toString();
}
