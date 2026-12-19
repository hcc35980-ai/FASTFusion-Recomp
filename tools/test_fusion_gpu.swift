// Verify the generated compute kernel with small test buffers, including an address past 4 GiB.
import Foundation
import Metal

guard let device = MTLCreateSystemDefaultDevice() else { fatalError("No Metal device") }
print("GPU \(device.name), maxBufferLength \(device.maxBufferLength)")
let queue = device.makeCommandQueue()!
for split in [false, true] {
    let file = split ? "segments.metal" : "dispatch.metal"
    let source = try String(contentsOfFile: "build/shaders/" + file, encoding: .utf8)
    let library = try device.makeLibrary(source: source, options: nil)
    let pipeline = try device.makeComputePipelineState(function: library.makeFunction(name: "main0")!)
    let descriptor = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: 1, height: 1, mipmapped: false)
    descriptor.storageMode = .shared
    descriptor.usage = .shaderWrite
    let image = device.makeTexture(descriptor: descriptor)!
    let command = queue.makeCommandBuffer()!
    let encoder = command.makeComputeCommandEncoder()!
    encoder.setComputePipelineState(pipeline)
    for i in 0..<(split ? 6 : 1) {
        let buffer = device.makeBuffer(length: 4096, options: .storageModeShared)!
        buffer.contents().storeBytes(of: Float(i + 1), as: Float.self)
        encoder.setBuffer(buffer, offset: 0, index: 17 - i)
    }
    encoder.setTexture(image, index: 0)
    let one = MTLSize(width: 1, height: 1, depth: 1)
    encoder.dispatchThreadgroups(one, threadsPerThreadgroup: one)
    encoder.endEncoding()
    command.commit()
    command.waitUntilCompleted()
    if let error = command.error { throw error }
    var pixel = SIMD4<Float>.zero
    image.getBytes(&pixel, bytesPerRow: 16, from: MTLRegionMake2D(0, 0, 1, 1), mipmapLevel: 0)
    precondition(pixel.x == (split ? 6 : 1), "unexpected GPU result \(pixel)")
    print("Verified \(file), sampled \(pixel.x)")
}
