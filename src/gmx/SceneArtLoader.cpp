#include "SceneArtLoader.hpp"

#include "VanLoader.hpp"

namespace oh::gmx {

std::vector<std::unique_ptr<SceneArtLoader>> sceneArtLoaders() {
  std::vector<std::unique_ptr<SceneArtLoader>> loaders;
  loaders.push_back(std::make_unique<VanLoader>());
  return loaders;
}

}
