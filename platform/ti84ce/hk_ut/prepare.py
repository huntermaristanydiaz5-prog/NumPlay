from pathlib import Path
import json
tools=Path(__file__).parent
main=Path('games/undertale/src/main.c')
s=main.read_text().replace('int main(void) {','__attribute__((noinline)) static int play_ut(void) {')
s+='\n'+(tools/'loader.inc').read_text()
s+='\n__asm__('+json.dumps((tools/'gate.s').read_text()+'\n.text\n')+');\n'
s+='\nint main(void) { if (!utboot()) return 1; return play_ut(); }\n'
main.write_text(s)
