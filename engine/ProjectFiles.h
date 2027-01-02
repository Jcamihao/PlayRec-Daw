#pragma once

#include "core/Status.h"
#include "engine/Conversions.h"

#include <map>
#include <vector>

// Arquivos usados por um projeto. Na memória as referências são sempre ABSOLUTAS (o desfazer continua válido
// quando o projeto muda de pasta); relativas só no .prc gravado. Nada aqui apaga, move ou sobrescreve arquivo
// do usuário: só copia.
namespace daw {
// Projeto com pasta própria (salvo como <Nome>/<Nome>.prc, ou rascunho): recebe cópias de tudo que usa.
bool isStructured(const juce::ValueTree& state);
void setStructured(juce::ValueTree state);
void setFlat(juce::ValueTree state);

// Subpasta do projeto (core/ProjectLayout.h), sem criar.
juce::File projectSubfolder(const juce::File& root, const char* utf8Name);

void absolutizeReferences(juce::ValueTree state, const juce::File& root);
// outsideAbsolute: o que está fora de root fica absoluto; sem ele, relativo (projetos antigos).
void relativizeReferences(juce::ValueTree state, const juce::File& root, bool outsideAbsolute);

struct Collected {
    std::map<juce::String, juce::String> moved;  // origem -> cópia dentro do projeto
    juce::StringArray missing;                   // o que o projeto usa e não entrou na pasta
    std::vector<juce::File> created;             // feitos nesta operação (arquivos e pastas), na ordem
    void rollback();                             // desfaz só o que esta operação criou
};

// Copia para root o que o estado (referências absolutas) usa de fora. O que está sob uma das preserve
// mantém o caminho relativo. mirror: pasta copiada inteira (rascunho: nem gravação solta se perde).
// only: se dado, copia só o que está dentro dessa pasta.
Status collectFiles(const juce::ValueTree& state, const juce::File& root, const juce::Array<juce::File>& preserve,
                    const juce::File& mirror, Collected& out, const juce::File& only = {});
void applyMoved(juce::ValueTree state, const Collected& collected);
}  // namespace daw
