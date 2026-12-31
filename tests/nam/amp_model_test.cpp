// Teste do modelo .nam sem dispositivo de áudio (alvo CMake daw_amp_test).
// Uso: daw_amp_test <pasta third_party/NeuralAmpModelerCore/example_models>
#include "engine/AmpModel.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <new>
#include <vector>

namespace {
std::atomic<bool> counting{false};
std::atomic<int> allocations{0};
int failures = 0;

void check(bool condition, const std::string& what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}
}  // namespace

void* operator new(std::size_t size)
{
    if (counting) {
        ++allocations;
    }
    if (void* p = std::malloc(size > 0 ? size : 1)) {
        return p;
    }
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main(int argc, char** argv)
{
    if (argc != 2) {
        std::cerr << "uso: daw_amp_test <pasta dos modelos de exemplo>\n";
        return 2;
    }
    const std::filesystem::path folder{argv[1]};
    std::string error;

    check(daw::AmpModel::load(folder / "nao-existe.nam", 48000.0, error) == nullptr && !error.empty(), "arquivo ausente");
    const auto broken = std::filesystem::temp_directory_path() / "daw-amp-quebrado.nam";
    std::ofstream(broken) << "{ isto nao e um modelo";
    error.clear();
    check(daw::AmpModel::load(broken, 48000.0, error) == nullptr && !error.empty(), "arquivo inválido");
    std::filesystem::remove(broken);

    {
        daw::AmpModel::LoadControl control;
        error.clear();
        check(daw::AmpModel::load(folder / "lstm.nam", 48000.0, error, &control) != nullptr && control.percent == 100,
              "carga acompanhada chega a 100%");
        daw::AmpModel::LoadControl stopped;
        stopped.cancel = true;
        error.clear();
        check(daw::AmpModel::load(folder / "lstm.nam", 48000.0, error, &stopped) == nullptr && !error.empty(),
              "carga cancelada não devolve modelo");
    }

    for (const char* name : {"wavenet_a1_standard.nam", "lstm.nam", "A2.nam"}) {
        for (const double rate : {44100.0, 48000.0, 96000.0}) {
            const std::string label = std::string(name) + " a " + std::to_string(static_cast<int>(rate));
            error.clear();
            auto model = daw::AmpModel::load(folder / name, rate, error);
            check(model != nullptr, label + ": " + error);
            if (model == nullptr) {
                continue;
            }
            if (std::string(name) == "wavenet_a1_standard.nam") {
                check(model->detail().find("Rede Standard, ") != std::string::npos, label + ": tamanho Standard: " + model->detail());
                check(model->brief().find("Standard") != std::string::npos, label + ": linha curta: " + model->brief());
            }
            if (std::string(name) == "lstm.nam") {
                check(model->detail().find("Rede") == std::string::npos, label + ": sem tamanho fora da WaveNet");
            }
            const auto curve = model->response({100.0, 1000.0, 8000.0});
            check(curve.size() == 3 && std::isfinite(curve[0]) && std::isfinite(curve[1]) && std::isfinite(curve[2]) &&
                      std::abs(curve[1]) < 40.0,
                  label + ": curva do modelo");
            std::vector<float> block(daw::AmpModel::kMaxBlock);
            double energy = 0.0;
            bool finite = true;
            int time = 0;
            allocations = 0;
            for (int k = 0; k < 100; ++k) {
                const int n = k % 2 == 0 ? 512 : 37;
                for (int i = 0; i < n; ++i) {
                    block[static_cast<std::size_t>(i)] =
                        0.25f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * (time + i) / rate));
                }
                counting = true;
                model->process(block.data(), n);
                counting = false;
                for (int i = 0; i < n; ++i) {
                    finite = finite && std::isfinite(block[static_cast<std::size_t>(i)]);
                    energy += static_cast<double>(block[static_cast<std::size_t>(i)]) * block[static_cast<std::size_t>(i)];
                }
                time += n;
            }
            check(finite, label + ": saída finita");
            check(energy > 1e-6, label + ": saída não é silêncio");
            check(allocations == 0, label + ": sem alocação no processamento (" + std::to_string(allocations) + ")");
            std::cout << label << " ok, " << model->detail() << '\n';
        }
    }
    if (failures == 0) {
        std::cout << "amp_model_test ok\n";
    }
    return failures == 0 ? 0 : 1;
}
