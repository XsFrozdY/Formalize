// Which row draws a setting.
#include "Ui/Rows/Rows.h"

namespace fz {

namespace { using Draw = double (PropertiesPanel::*)(Gfx&, const PropRow&, Node*, double, const Rect&); }

double PropertiesPanel::DrawRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    static const std::map<RowKind, Draw> kKinds = {
        { RowKind::Heading, &PropertiesPanel::HeadingRow },
        { RowKind::Check, &PropertiesPanel::CheckRow },
        { RowKind::Number, &PropertiesPanel::NumberRow },
        { RowKind::Choice, &PropertiesPanel::ChoiceRow },
        { RowKind::Catalog, &PropertiesPanel::CatalogRow },
        { RowKind::Text, &PropertiesPanel::TextRow },
        { RowKind::MultiText, &PropertiesPanel::MultiTextRow },
        { RowKind::Code, &PropertiesPanel::CodeRow },
        { RowKind::Color, &PropertiesPanel::ColorRow },
        { RowKind::Channel, &PropertiesPanel::ChannelRow },
    };
    static const std::map<std::string, Draw> kSpecial = {
        { "points", &PropertiesPanel::PointsRow },
        { "fxparams", &PropertiesPanel::EffectSettingsRow },
        { "layouts", &PropertiesPanel::LayoutsRow },
        { "logic", &PropertiesPanel::LogicRow },
        { "fxkind", &PropertiesPanel::EffectKindRow },
        { "role", &PropertiesPanel::RoleRow },
        { "quicktype", &PropertiesPanel::QuickTypeRow },
        { "anchorto", &PropertiesPanel::AnchorToRow },
        { "textshows", &PropertiesPanel::TextShowsRow },
        { "textadd", &PropertiesPanel::TextAddRow },
        { "shapekind", &PropertiesPanel::ShapeKindRow },
        { "strokewidth", &PropertiesPanel::StrokeWidthRow },
        { "gradstops", &PropertiesPanel::GradientStopsRow },
        { "copyshape", &PropertiesPanel::CopyShapeRow },
        { "generators", &PropertiesPanel::GeneratorsRow },
    };
    if (row.kind == RowKind::Special) { auto s = kSpecial.find(row.spec); return s == kSpecial.end() ? 0 : (this->*s->second)(g, row, n, y, a); }
    auto k = kKinds.find(row.kind);
    return k == kKinds.end() ? 0 : (this->*k->second)(g, row, n, y, a);
}

} // namespace fz
