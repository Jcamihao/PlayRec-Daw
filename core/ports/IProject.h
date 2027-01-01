#pragma once

#include "core/Result.h"
#include "core/Status.h"
#include "core/ports/IChangeListener.h"
#include <filesystem>
#include <string>
#include <vector>

namespace daw {
class IProject {
public:
    virtual ~IProject() = default;
    virtual Status create(const std::filesystem::path& path) = 0;
    virtual Status open(const std::filesystem::path& path) = 0;
    virtual Status save() = 0;
    // Grava o estado atual em outro arquivo, sem mudar o projeto aberto nem o "não salvo".
    // Recusa o próprio arquivo do projeto e um arquivo que já existe.
    virtual Status saveCopy(const std::filesystem::path& file) = 0;
    // Projeto vazio "Sem título" numa pasta de rascunho; o que for gravado fica lá até o primeiro salvar.
    virtual Status createUntitled() = 0;
    // Cria <pasta de path>/<Nome>/<Nome>.prc (core/ProjectLayout.h) e copia para lá tudo que o projeto usa.
    // Projeto existente só é substituído com overwrite e se path for o próprio arquivo dele.
    virtual Status saveAs(const std::filesystem::path& path, bool overwrite) = 0;
    virtual bool isUntitled() const = 0;
    virtual Status close() = 0;
    // Arquivos que o último salvar não conseguiu levar para a pasta (ausentes); esvazia a lista.
    virtual std::vector<std::string> takeSaveWarnings() = 0;
    // Destino padrão do Exportar WAV; erro se o projeto não tem pasta própria.
    virtual Result<std::filesystem::path> exportFolder() const = 0;
    virtual bool hasUnsavedChanges() const = 0;  // false sem projeto aberto
    virtual Result<std::filesystem::path> path() const = 0;  // arquivo do projeto aberto
    virtual void addListener(IChangeListener& listener) = 0;
    virtual void removeListener(IChangeListener& listener) = 0;
};
}  // namespace daw
