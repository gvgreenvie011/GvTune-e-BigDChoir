# Green View Records - Plugins VST3

Dois plugins num projeto so:

- **Gv Tune**: afinacao de voz, do natural ao hard tune (efeito "T-Pain").
- **BigD Choir**: le a sua melodia e cria um coral em 4 vozes (soprano, contralto, tenor e baixo),
  escolhendo acordes dentro da tonalidade e conduzindo as vozes de forma musical.

## Como gerar os .vst3 (sem instalar nada)
1. Crie um repositorio novo e publico no GitHub (ex.: `GreenViewPlugins`).
2. Suba o conteudo desta pasta: `CMakeLists.txt`, `README.md`, `.gitignore`, pasta `Assets` e pasta `Source`.
3. Crie o arquivo `.github/workflows/build.yml` pelo site (Add file > Create new file) colando o
   conteudo de `COLAR_NO_GITHUB/build.yml`.
4. Aba **Actions**: espere o build ficar verde (10 a 15 min) e baixe os dois artefatos:
   **GvTune-VST3** e **BigDChoir-VST3**.
5. Copie as pastas `Gv Tune.vst3` e `BigD Choir.vst3` (ignore os .exp e .lib) para
   `C:\Program Files\Common Files\VST3`, feche o FL Studio e rescaneie os plugins.

## Gv Tune
- **Tonalidade/Escala**: notas para onde a voz sera puxada ("Cromatica" = qualquer nota).
- **Velocidade**: 0 ms = hard tune (degraus); 50-150 ms = correcao natural; acima disso so corrige o grosso.
- **Mix**, **Transpor** (+-12 semitons), **Vibrato** (profundidade e taxa), **Saida**.
- **Afinar pelo MIDI** (opcional): a voz vai para as notas que voce segura no teclado.
- Consoantes e trechos sem nota passam intactos.

## BigD Choir
- Escolha **Tonalidade**, **Escala** e **Sua voz e** (soprano, contralto ou tenor): as outras 3 partes
  sao geradas em volta da sua.
- **Acordes**: triades, setimas ou nonas. **Coro**: 1 ou 2 cantores por parte.
- Cada parte tem liga/desliga, volume e pan. **Dobrar minha voz** adiciona uma copia da sua parte.
- **Humanizacao**: pequenas variacoes de afinacao e tempo. **Consoantes**: letras como S e T passam pelo coral.
- A janela mostra o acorde escolhido e a nota de cada parte.

## Limites desta versao
- Uma nota por vez (voz solo, seca, sem reverb).
- Latencia de ~40 ms (o FL compensa sozinho).
- O baixo desce no maximo 17 semitons abaixo da sua voz (alem disso a tecnica de transposicao falha).
  Se voce canta como soprano, o baixo fica mais agudo que o de um coral real.
- A qualidade nao iguala a de plugins comerciais: em intervalos grandes ainda pode soar sintetico.
