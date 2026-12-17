// NorthPiedmont5 - lettura dei file del Nord Lead 4 (.nl4s programma, .nl4p performance) che l'utente possiede.
// Traduce i valori dei pannello originale nei parametri di NorthPiedmont5. Nessun suono viene incluso nel plugin:
// si leggono solo i file scelti dall'utente. Senza JUCE, cosi' si prova anche da riga di comando.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace np5
{
struct ImportedSlot
{
    bool on = true;
    std::vector<std::pair<std::string, float>> values;   // id di base del parametro (senza prefisso dello slot), valore "plain"
};

// programma: 343 byte, "CBIN....nl4s"
bool decodeNl4Program (const uint8_t* data, size_t size, ImportedSlot& out);
// performance: 1295 byte, "CBIN....nl4p", quattro slot A-D
bool decodeNl4Performance (const uint8_t* data, size_t size, std::array<ImportedSlot, 4>& out);
// valori grezzi di un campo, per le prove (-1 se il campo non esiste)
int nl4RawField (const uint8_t* data, size_t size, int byteBase, const char* name);
}
