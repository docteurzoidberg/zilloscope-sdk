#include "fighters_pictures.h"

#include <string>

namespace megazillo {
namespace fighters {

using namespace zilloscope;

Pictures::Pictures(const AssetPack &pack) {
  const auto section = [&](const std::string &of, const char *what) { return pack.section((of + what).c_str()); };
  for (int i = 0; i < kFighters; i++) {
    std::string name = kCharacters[i].name;
    for (char &c : name)
      c = char(c | 32);
    const AssetSection betweens = section(name, "_betweens");
    Figure &figure = figures_[i];
    figure = {section(name, "_colors").array<uint32_t>(), section(name, "_sprites").array<Sprite>(),
              betweens.array<Between>(), betweens.count<Between>(), section(name, "_runs").data};
    if (!figure.colors || !figure.sprites || !figure.betweens || !figure.runs)
      return;
  }
  for (int i = 0; i < kPlaces; i++) {
    const std::string name = kPlacesInTurn[i].name;
    const AssetSection planes = section(name, "_planes");
    const PlaneData *data = planes.array<PlaneData>();
    const uint32_t *colors = section(name, "_colors").array<uint32_t>();
    const uint8_t *cells = section(name, "_cells").data;
    if (!data || !colors || !cells || planes.count<PlaneData>() > size_t(kMostPlanes))
      return;
    for (size_t n = 0; n < planes.count<PlaneData>(); n++)
      planes_[i][n] = {data[n].w, data[n].top, data[n].h, data[n].slide, data[n].full != 0, colors + data[n].colors, cells + data[n].cells};
  }
  whole_ = true;
}

}  // namespace fighters
}  // namespace megazillo
