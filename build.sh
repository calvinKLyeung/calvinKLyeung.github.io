mkdir -p build/clay                                                       \
&& clang                                                                  \
-Wall                                                                     \
-Os                                                                       \
-DCLAY_WASM                                                               \
-mbulk-memory                                                             \
--target=wasm32                                                           \
-nostdlib                                                                 \
-Wl,--strip-all                                                           \
-Wl,--export-dynamic                                                      \
-Wl,--no-entry                                                            \
-Wl,--export=__heap_base                                                  \
-Wl,--export=ACTIVE_RENDERER_INDEX                                        \
-Wl,--export=CAROUSEL_TO                                                  \
-Wl,--export=CAROUSEL_TARGET                                              \
-Wl,--export=LOOP_TARGET                                                  \
-Wl,--export=LOOP_PERIOD                                                  \
-Wl,--export=ACTIVE_SECTION                                               \
-Wl,--export=SCROLL_TO                                                    \
-Wl,--export=BACK_TO_TOP                                                  \
-Wl,--export=LIGHTBOX                                                     \
-Wl,--export=TOUCH_SCREEN                                                 \
-Wl,--export=SEASON                                                       \
-Wl,--export=EFFECTS_ON                                                   \
-Wl,--export=PALETTE                                                      \
-Wl,--initial-memory=6553600                                              \
-o build/clay/index.wasm                                                  \
main.c                                                                    \
&& cp index.html build/index.html                                         \
&& rm -rf build/clay/fonts build/clay/images                              \
&& cp -r fonts/ build/clay/fonts                                          \
&& cp -r images/ build/clay/images
