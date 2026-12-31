// Verified Xbox ABI: up to three input buffers, each paired with a size,
// followed by a caller-specified output buffer and byte count. SHA-1 output
// is always 20 bytes and is truncated only when the caller supplies less.
PPC_FUNC(__imp__XeCryptSha) {
    const uint32_t inputs[] = {ctx.r3.u32, ctx.r5.u32, ctx.r7.u32};
    const uint32_t inputSizes[] = {ctx.r4.u32, ctx.r6.u32, ctx.r8.u32};
    const uint32_t output = ctx.r9.u32;
    const uint32_t outputSize = ctx.r10.u32;
    sha1::SHA1 sha;
    for (size_t index = 0; index < 3; ++index) {
        if (inputs[index] && inputSizes[index]) sha.processBytes(base + inputs[index], inputSizes[index]);
    }
    uint8_t digest[20]{};
    sha.finalize(digest);
    if (output && outputSize) {
        const uint32_t bytes = std::min<uint32_t>(outputSize, sizeof(digest));
        const RuntimeGuestWriteCompletion outputCompletion(output, bytes);
        std::memcpy(base + output, digest, bytes);
    }
    std::cout << "IMPORT_CALL name=__imp__XeCryptSha input1=0x" << std::hex << inputs[0]
              << " bytes1=0x" << inputSizes[0] << " output=0x" << output
              << " output_bytes=0x" << outputSize << std::dec << '\n';
}
