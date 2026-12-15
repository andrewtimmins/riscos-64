# Read after Chocolate Doom's project() (CMAKE_PROJECT_INCLUDE): the
# installed SDL2_mixer config defines only SDL2_mixer::SDL2_mixer-static,
# Chocolate Doom links SDL2_mixer::SDL2_mixer.  The static library, on SDL2.
add_library(SDL2_mixer::SDL2_mixer STATIC IMPORTED)
set_target_properties(SDL2_mixer::SDL2_mixer PROPERTIES
  IMPORTED_LOCATION "${SDL2_MIXER_LIBRARY}"
  INTERFACE_INCLUDE_DIRECTORIES "${SDL2_MIXER_INCLUDE_DIR}"
  INTERFACE_LINK_LIBRARIES "SDL2::SDL2")
