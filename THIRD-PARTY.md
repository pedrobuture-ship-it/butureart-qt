# Componentes de terceiros

O código do ButureArt está sob a PolyForm Noncommercial 1.0.0 (veja `LICENSE` e `NOTICE`). As partes abaixo
são de terceiros e continuam com as próprias licenças.

| Componente | Uso | Licença |
|---|---|---|
| Qt 6 (Core, Gui, Network, Qml, Quick, Quick Controls 2, DBus, Concurrent; Test nos testes) | interface e motor | LGPL-3.0 (ligação dinâmica) |
| Lucide | ícones (convertidos em `src/qml/Icons.js` por `tools/icons.mjs`) | ISC |
| FFmpeg | exportação de GIF, APNG, WebP, MP4 e WebM (chamado como programa externo, não incluído) | LGPL-2.1+ ou GPL, conforme a build instalada |
| Arquivos iniciais dos apps do Omarchy (`bin/`, `src/theme.*`, `src/translator.*`, `.github/`) | base do projeto | MIT, abaixo |

O mascote (tatu-bola, `share/butureart.svg` e `docs/art/`) é do projeto e segue a licença do código.

## MIT, arquivos iniciais do Omarchy

Copyright (c) David Heinemeier Hansson

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of
the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
