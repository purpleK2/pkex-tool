project('pkex-tool',
        'c',
        version: '0.1')

libpkex = dependency('libpkex', required: true)
inih = dependency('inih', required: true)

subdir('src')

executable('pkex-tool', sources,
           dependencies: [libpkex, inih])
