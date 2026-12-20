#pragma once
#import <Metal/Metal.h>

namespace oh {

inline constexpr auto scenePixelFormat = MTLPixelFormatBGRA8Unorm;

// Subtract is the GameMaker bm_subtract. Despite its name, it multiplies the picture by one minus the color.
// The last two take pictures with straight alpha, as the surfaces of GameMaker have it, for normal and for additive drawing.
enum class BlendMode { Replace, PremultipliedAlpha, Subtract, StraightAlpha, StraightAdditive };

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, BlendMode blend);

}
