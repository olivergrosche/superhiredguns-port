/* the takeover of the game files, tried on the PC: importtest <target> <search root>   or   importtest <target> -f <file> ... (what a player would pick) */
#include "../src/import.c"
FILE *data_open(const char *p) { return fopen(p, "rb"); }
int main(int ac, char **av)
{
    if (ac < 3) return 2;
    const bool ok = !strcmp(av[2], "-f") ? import_files((const char *const *)av + 3, ac - 3, av[1]) : import_search(av[2], av[1], 4);
    printf("%s: %s, vollstaendig %d\n", av[ac > 3 ? 3 : 2], ok ? "uebernommen" : "nichts gefunden", whole(av[1])); return !ok;
}
