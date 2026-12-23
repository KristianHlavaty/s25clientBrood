// SPDX-License-Identifier: GPL-2.0-or-later

#include "ctrlMapWorkshop.h"
#include "GlobalGameSettings.h"
#include "Loader.h"
#include "RttrConfig.h"
#include "addons/const_addons.h"
#include "controls/ctrlButton.h"
#include "controls/ctrlCheck.h"
#include "controls/ctrlComboBox.h"
#include "controls/ctrlEdit.h"
#include "controls/ctrlGeneratorPreview.h"
#include "controls/ctrlProgress.h"
#include "controls/ctrlText.h"
#include "files.h"
#include "ogl/glFont.h"
#include "ingameWindows/iwMapGenerator.h"
#include "mapGenerator/GeneratedMapIO.h"
#include "mapGenerator/Harbors.h"
#include "mapGenerator/RandomMap.h"
#include "mapGenerator/Resources.h"
#include "mapGenerator/Terrain.h"
#include "libsiedler2/ArchivItem_Map.h"
#include "s25util/colors.h"
#include <random>

namespace {
enum
{
    NameLabel, Name, SeedLabel, Seed, Preview, Status, Hint, Passes, Brood, Reroll, Save, RichnessLabel, Richness, FirstLayer
};

unsigned newSeed()
{
    std::random_device random;
    return std::uniform_int_distribution<unsigned>(10000000, 99999999)(random);
}

constexpr const char* tips[] = {
  "Scroll to zoom, drag to pan, double-click to reset", "Player starts before lobby rules", "Harbor points with sea access",
  "Gold deposits", "Iron deposits", "Coal deposits", "Underground granite", "Fish deposits",
  "Groundwater under default rules", "Trees and palms", "Surface stone piles", "Animal spawns before lobby rules",
  "Open ground where a farmer can sow at map start", "Military sites need owned land and room for a flag"};
static_assert(std::size(tips) == ctrlGeneratorPreview::numLayers);
} // namespace

ctrlMapWorkshop::ctrlMapWorkshop(iwMapGenerator& owner, unsigned id, std::shared_ptr<const WorldDescription> world)
    : ctrlGroup(&owner, id), owner(owner), world(std::move(world))
{
    constexpr auto grey = TextureColor::Grey;
    constexpr auto green = TextureColor::Green2;
    addText(NameLabel, DrawPoint(270, 34), _("Map name"), COLOR_YELLOW, FontStyle{}, NormalFont);
    addEdit(Name, DrawPoint(358, 29), Extent(220, 24), grey, NormalFont, 23);
    addText(SeedLabel, DrawPoint(592, 34), _("Seed"), COLOR_YELLOW, FontStyle{}, NormalFont);
    auto* seed = addEdit(Seed, DrawPoint(640, 29), Extent(106, 24), grey, NormalFont, 8);
    seed->setType(EditType::Number);
    seed->setText(newSeed());
    seed->setNotify();
    defaultName = "World " + seed->getText();
    getCtrl<ctrlEdit>(Name)->setText(defaultName);

    preview = addCtrl(std::make_unique<ctrlGeneratorPreview>(this, Preview, DrawPoint(270, 62), Extent(476, 344)));
    addText(Status, DrawPoint(508, 412), "", COLOR_YELLOW, FontStyle::CENTER, NormalFont)->setMaxWidth(476);
    for(unsigned i = 0; i < ctrlGeneratorPreview::numLayers; ++i)
    {
        const DrawPoint pos(270 + (i % 7) * 68, 435 + (i / 7) * 29);
        addTextButton(FirstLayer + i, pos, Extent(65, 25), grey, ctrlGeneratorPreview::layerName(i), SmallFont);
    }
    addText(Hint, DrawPoint(508, 499), "", COLOR_YELLOW, FontStyle::CENTER, NormalFont)->setMaxWidth(476);
    addText(RichnessLabel, DrawPoint(20, 379), _("Ore yield:"), COLOR_YELLOW, FontStyle{}, NormalFont);
    const auto* granite = owner.getCtrl<ctrlProgress>(iwMapGenerator::ID_pgGraniteRatio);
    auto* richness = addComboBox(Richness, DrawPoint(granite->getPos().x, 374), granite->getSize(), grey, NormalFont, 90);
    richness->addItem(_("Mixed 1-7"));
    richness->addItem(_("Low 1-3"));
    richness->addItem(_("Rich 5-7"));
    richness->addItem(_("Full 7"));
    richness->setSelection(0);
    selectLayer(0);
    addCheckBox(Passes, DrawPoint(20, 475), Extent(230, 23), grey, _("Mountain passes"), NormalFont)
      ->setTooltip(_("Replace blocked peaks with walkable rock and clear outpost sites on wide ridges."));
    GlobalGameSettings settings;
    settings.loadSettings();
    auto* brood = addCheckBox(Brood, DrawPoint(20, 502), Extent(230, 23), grey, _("Brood preview"), NormalFont);
    brood->setChecked(settings.isEnabled(AddonId::BROOD_GRAPHICS));
    brood->setTooltip(_("Preview only. Enable Brood environment graphics in the lobby to play with these colors."));
    addTextButton(Reroll, DrawPoint(270, 529), Extent(232, 25), green, _("New seed"), NormalFont,
                  _("Generate another map with the same settings"));
    addTextButton(Save, DrawPoint(514, 529), Extent(232, 25), green, _("Save map"), NormalFont,
                  _("Save and select this map under Own maps"));
}

void ctrlMapWorkshop::showStatus(const std::string& text, bool error)
{
    auto* label = getCtrl<ctrlText>(Status);
    label->setText(text);
    label->setTextColor(error ? COLOR_ORANGE : COLOR_YELLOW);
}

void ctrlMapWorkshop::requestPreview()
{
    const bool landOnly = owner.readSettings().style == rttr::mapGenerator::MapStyle::Land;
    owner.getCtrl<ctrlComboBox>(iwMapGenerator::ID_cbIslands)->setVisible(!landOnly);
    owner.getCtrl<ctrlText>(iwMapGenerator::ID_txtIslands)->setText(
      landOnly ? _("Islands unavailable on land") : _("Islands"));
    pending = std::chrono::steady_clock::now() + std::chrono::milliseconds(180);
    current.clear();
    preview->setVisible(false);
    getCtrl<ctrlButton>(Save)->setEnabled(false);
    showStatus(_("Generating map..."));
}

void ctrlMapWorkshop::msgPaintBefore()
{
    ctrlGroup::msgPaintBefore();
    if(!isVisible())
        return;

    try
    {
        if(job.valid())
        {
            if(job.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            if(pending)
                job = {}; // Superseded, including any exception from the old settings.
            else
            {
                auto result = job.get();
                preview->setGeneratedMap(dynamic_cast<const libsiedler2::ArchivItem_Map&>(*result.archive[0]),
                                         result.harbors, result.outposts, std::move(result.fields));
                preview->setBroodEnvironment(getCtrl<ctrlCheck>(Brood)->isChecked());
                current = std::move(result.archive);
                preview->setVisible(true);
                getCtrl<ctrlButton>(Save)->setEnabled();
                showStatus(preview->getSummary());
            }
        }
        if(!pending || std::chrono::steady_clock::now() < *pending)
            return;
        pending.reset();
        const auto text = getCtrl<ctrlEdit>(Seed)->getText();
        const unsigned seed = text.empty() ? 0u : std::stoul(text);
        if(!seed)
        {
            showStatus(_("Enter a seed from 1 to 99999999."), true);
            return;
        }
        auto settings = owner.readSettings();
        settings.oreRichness = static_cast<rttr::mapGenerator::OreRichness>(
          getCtrl<ctrlComboBox>(Richness)->getSelection().value());
        settings.mountainPasses = getCtrl<ctrlCheck>(Passes)->isChecked();
        // Capture owned data only. The future joins on destruction, even if the dialog closes mid-generation.
        job = std::async(std::launch::async, [settings, seed, data = world] {
            using namespace rttr::mapGenerator;
            RandomUtility rnd(seed);
            auto map = generateRandomMap(rnd, *data, settings);
            removeUnusableDeposits(map);
            return Result{map.createArchiv(), getUsableHarbors(map), std::move(map.mountainPasses),
                          getArableLand(map)};
        });
    } catch(const std::exception&)
    {
        showStatus(_("Cannot generate map. Try a larger size or a new seed."), true);
    }
}

void ctrlMapWorkshop::msgCheckboxChange(unsigned id, bool checked)
{
    if(id == Passes)
        requestPreview();
    else if(id == Brood && preview->isVisible())
        preview->setBroodEnvironment(checked);
}

void ctrlMapWorkshop::msgEditChange(unsigned id)
{
    if(id == Seed)
    {
        auto* name = getCtrl<ctrlEdit>(Name);
        if(name->getText() == defaultName)
        {
            defaultName = "World " + getCtrl<ctrlEdit>(Seed)->getText();
            name->setText(defaultName);
        }
        requestPreview();
    }
}

void ctrlMapWorkshop::msgComboSelectItem(unsigned id, unsigned)
{
    if(id == Richness)
        requestPreview();
}

void ctrlMapWorkshop::drawImpl()
{
    ctrlGroup::drawImpl();
    if(!GeneratorLayers::isOre(selectedLayer))
        return;

    const DrawPoint origin = getDrawPos() + DrawPoint(397, 510);
    NormalFont->draw(origin - DrawPoint(12, 0), _("Units per node"), FontStyle::RIGHT | FontStyle::VCENTER, COLOR_YELLOW);
    for(unsigned amount = 1; amount <= 7; ++amount)
    {
        const auto pos = origin + DrawPoint((amount - 1) * 46, 0);
        drawRectangle(Rect(pos - DrawPoint(1, 9), Extent(23, 18)), COLOR_BLACK);
        drawRectangle(Rect(pos - DrawPoint(0, 8), Extent(21, 16)), GeneratorLayers::oreColor(selectedLayer, amount));
        NormalFont->draw(pos + DrawPoint(25, 0), std::to_string(amount), FontStyle::VCENTER, COLOR_YELLOW);
    }
}

void ctrlMapWorkshop::selectLayer(unsigned index)
{
    selectedLayer = index;
    preview->setLayer(index);
    getCtrl<ctrlText>(Hint)->setVisible(!GeneratorLayers::isOre(index));
    getCtrl<ctrlText>(Hint)->setText(_(tips[index]));
    for(unsigned i = 0; i < ctrlGeneratorPreview::numLayers; ++i)
    {
        auto* button = getCtrl<ctrlButton>(FirstLayer + i);
        button->setChecked(i == index);
        button->setTexture(i == index ? TextureColor::Green2 : TextureColor::Grey);
    }
    if(current.size())
        showStatus(preview->getSummary());
}

void ctrlMapWorkshop::msgButtonClick(unsigned id)
{
    if(id == Save && current.size())
        save();
    else if(id == Reroll)
        getCtrl<ctrlEdit>(Seed)->setText(newSeed());
    else if(id >= FirstLayer && id < FirstLayer + ctrlGeneratorPreview::numLayers)
        selectLayer(id - FirstLayer);
}

void ctrlMapWorkshop::save()
{
    boost::filesystem::path saved;
    try
    {
        saved = rttr::mapGenerator::saveGeneratedMap(RTTRCONFIG.expandPath(s25::folders::mapsOwn), current,
                                                    getCtrl<ctrlEdit>(Name)->getText());
    } catch(const std::exception& e)
    {
        showStatus(e.what(), true);
        return;
    }
    owner.mapSaved(saved);
}
