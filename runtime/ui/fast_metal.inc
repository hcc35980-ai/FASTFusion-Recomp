// FAST launcher only. The race renderer takes over this same layer at Play.
struct FastMetal {
    SDL_Window *window;
    CAMetalLayer *layer;
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    id<CAMetalDrawable> drawable;
    id<MTLCommandBuffer> buffer;
    id<MTLRenderCommandEncoder> encoder;

    explicit FastMetal(SDL_Window *win) : window(win) {
        layer = (__bridge CAMetalLayer *)ui_metal_layer();
        device = (__bridge id<MTLDevice>)ui_metal_device();
        queue = [device newCommandQueue];
        if (!queue) {
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FAST Fusion", "Could not start Metal.", win);
            exit(1);
        }
        if (getenv("LARECOMP_LAUNCHER_SHOT")) layer.framebufferOnly = NO;
    }

    bool begin(const float colour[4]) {
        int w, h;
        SDL_GetWindowSizeInPixels(window, &w, &h);
        if (w <= 0 || h <= 0 || (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)) return false;
        layer.drawableSize = CGSizeMake(w, h);
        drawable = [layer nextDrawable];
        if (!drawable) return false;
        MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor renderPassDescriptor];
        auto target = pass.colorAttachments[0];
        target.texture = drawable.texture;
        target.loadAction = MTLLoadActionClear;
        target.clearColor = MTLClearColorMake(colour[0], colour[1], colour[2], colour[3]);
        target.storeAction = MTLStoreActionStore;
        buffer = [queue commandBuffer];
        encoder = [buffer renderCommandEncoderWithDescriptor:pass];
        ImGui_ImplMetal_NewFrame(pass);
        return true;
    }

    void end(bool capture) {
        ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), buffer, encoder);
        [encoder endEncoding];
        id<MTLTexture> copy = nil;
        if (capture) {
            id<MTLTexture> src = drawable.texture;
            auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:src.pixelFormat
                width:src.width height:src.height mipmapped:NO];
            desc.storageMode = MTLStorageModeShared;
            copy = [device newTextureWithDescriptor:desc];
            auto blit = [buffer blitCommandEncoder];
            [blit copyFromTexture:src toTexture:copy];
            [blit endEncoding];
        }
        [buffer presentDrawable:drawable];
        [buffer commit];
        if (copy) {
            [buffer waitUntilCompleted];
            SDL_Surface *image = SDL_CreateSurface((int)copy.width, (int)copy.height, SDL_PIXELFORMAT_BGRA32);
            if (image) {
                [copy getBytes:image->pixels bytesPerRow:image->pitch
                    fromRegion:MTLRegionMake2D(0, 0, copy.width, copy.height) mipmapLevel:0];
                const char *file = getenv("LARECOMP_SHOT_PATH");
                SDL_SavePNG(image, file ? file : "build/launcher.png");
                SDL_DestroySurface(image);
            }
        }
        encoder = nil;
        buffer = nil;
        drawable = nil;
    }
};
