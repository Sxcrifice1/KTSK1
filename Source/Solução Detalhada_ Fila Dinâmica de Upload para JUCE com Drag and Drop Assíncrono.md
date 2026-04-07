# Solução Detalhada: Fila Dinâmica de Upload para JUCE com Drag and Drop Assíncrono

## 1. O Problema do Travamento em Drops Sequenciais

O problema de travamento da interface ao arrastar e soltar arquivos de áudio um a um, sequencialmente, é um cenário comum em aplicações com UI responsiva. Ele ocorre porque o método `filesDropped` da interface `juce::FileDragAndDropTarget` é executado na **Thread de UI** (também conhecida como Message Thread em JUCE). Se qualquer operação demorada, como a leitura de um arquivo grande ou o início de um upload de rede, for realizada diretamente dentro deste método, a Thread de UI será bloqueada. Enquanto a Thread de UI estiver bloqueada, a aplicação não consegue processar novos eventos de interação do usuário, incluindo novos eventos de `drag and drop`, resultando na percepção de que o programa travou ou ignorou os drops subsequentes.

A solução reside em garantir que o método `filesDropped` faça o mínimo possível na Thread de UI: apenas enfileirar a tarefa de upload e retornar imediatamente. O processamento pesado deve ser delegado a threads de background.

## 2. Arquitetura Proposta

Para resolver este problema e implementar uma fila dinâmica de upload com limite de concorrência, utilizaremos os seguintes componentes do JUCE:

*   **`juce::FileDragAndDropTarget`**: Uma interface que o componente da UI implementará para receber eventos de `drag and drop` de arquivos.
*   **`juce::ThreadPool`**: Gerencia um pool de threads de background, permitindo a execução de múltiplas tarefas concorrentemente, mas com um número limitado de threads para evitar sobrecarga do sistema.
*   **`juce::ThreadPoolJob`**: Uma classe base para tarefas que serão executadas pelo `ThreadPool`. Cada upload de arquivo será encapsulado em uma instância de `ThreadPoolJob`.
*   **`juce::ChangeBroadcaster` e `juce::ChangeListener`**: Mecanismos de comunicação seguros entre threads para notificar a Thread de UI sobre o progresso ou a conclusão dos uploads sem bloquear a UI.
*   **`juce::URL` e `juce::WebInputStream`**: Para realizar as operações de upload HTTP de forma assíncrona dentro dos `ThreadPoolJob`s.

### Diagrama de Fluxo de Dados

```mermaid
graph TD
    A["Usuário arrasta e solta arquivo(s)"] --> B{"Componente da UI (implementa FileDragAndDropTarget)"}
    B -- "filesDropped()" --> C["UploadManager (enfileira tarefa)"]
    C -- "addJob()" --> D["juce::ThreadPool"]
    D -- "Executa em thread de background" --> E["UploadJob (realiza upload)"]
    E -- "Notifica conclusão/progresso" --> F["UploadManager (recebe notificação)"]
    F -- "Notifica UI" --> B
    E -- "Erro/Sucesso" --> F
```

## 3. Implementação Detalhada

### 3.1. `UploadJob`: A Tarefa de Upload Individual

Esta classe encapsula a lógica de upload para um único arquivo. Ela herda de `juce::ThreadPoolJob` para ser executada em uma thread de background e de `juce::ChangeBroadcaster` para notificar seu `ChangeListener` (o `UploadManager`) sobre seu status.

```cpp
// UploadJob.h
#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>

class UploadJob : public juce::ThreadPoolJob, public juce::ChangeBroadcaster
{
public:
    enum class Status
    {
        Pending,
        InProgress,
        CompletedSuccess,
        CompletedFailure
    };

    UploadJob(const juce::File& fileToUpload, int id)
        : ThreadPoolJob("Uploading " + fileToUpload.getFileName()),
          file(fileToUpload),
          jobId(id),
          currentStatus(Status::Pending)
    {
    }

    ~UploadJob() override
    {
        // Certifique-se de que todos os ChangeListeners foram removidos
        removeAllChangeListeners();
    }

    juce::ThreadPoolJob::JobStatus runJob() override
    {
        setStatus(Status::InProgress);
        DBG("Starting upload for: " << file.getFullPathName());

        // --- Lógica de Upload Real --- 
        // Substitua esta seção pela sua lógica de upload HTTP real.
        // Exemplo usando juce::URL para um POST simples:
        juce::URL url("http://your-upload-server.com/upload");
        url = url.withFileToUpload("file", file);

        juce::StringPairArray headers;
        // Adicione quaisquer cabeçalhos necessários, como autenticação
        // headers.set("Authorization", "Bearer your_token");

        int statusCode = 0;
        juce::String responseText;

        if (auto* stream = url.createInputStream(false, nullptr, nullptr, juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inBody)
                                                                       .withExtraHeaders(headers)
                                                                       .withConnectionTimeoutMs(10000)))
        {
            responseText = stream->readEntireStreamAsString();
            statusCode = stream->getStatusCode();
            delete stream;
        }

        if (statusCode >= 200 && statusCode < 300)
        {
            DBG("Upload successful for: " << file.getFileName() << ", Response: " << responseText);
            setStatus(Status::CompletedSuccess);
        }
        else
        {
            DBG("Upload failed for: " << file.getFileName() << ", Status: " << statusCode << ", Response: " << responseText);
            setStatus(Status::CompletedFailure);
        }
        // --- Fim da Lógica de Upload Real ---

        // Notifica o UploadManager (que é um ChangeListener) que este job terminou.
        // O sendChangeMessage() é seguro para ser chamado de qualquer thread.
        sendChangeMessage();

        return jobHasFinished;
    }

    const juce::File& getFile() const { return file; }
    int getJobId() const { return jobId; }
    Status getStatus() const { return currentStatus; }

private:
    void setStatus(Status newStatus)
    {
        // Use um ScopedLock para proteger o acesso a currentStatus se ele puder ser lido por outras threads
        // Neste caso, ele é lido apenas pelo UploadManager na thread de UI, então não é estritamente necessário aqui,
        // mas é uma boa prática para estados compartilhados.
        juce::ScopedLock lock(statusLock);
        currentStatus = newStatus;
    }

    juce::File file;
    int jobId;
    Status currentStatus;
    juce::CriticalSection statusLock; // Para proteger currentStatus

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UploadJob)
};
```

### 3.2. `UploadManager`: Gerenciador da Fila e Concorrência

Esta classe é responsável por receber os arquivos do `FileDragAndDropTarget`, adicioná-los à fila de processamento (`juce::ThreadPool`) e gerenciar o estado geral dos uploads. Ela também atua como `juce::ChangeListener` para os `UploadJob`s, recebendo notificações quando um upload é concluído.

```cpp
// UploadManager.h
#pragma once

#include "UploadJob.h"
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>

class UploadManager : public juce::ChangeBroadcaster, public juce::ChangeListener
{
public:
    UploadManager(int maxConcurrentUploads = 3)
        : pool(maxConcurrentUploads),
          nextJobId(0)
    {
    }

    ~UploadManager() override
    {
        // Garante que o pool de threads seja parado e os jobs sejam limpos
        pool.removeAllJobs(true, 5000); // Interrompe jobs em execução e espera até 5 segundos
        pool.stopAllThreads();

        // Remove todos os listeners dos jobs restantes (se houver)
        for (auto* job : activeJobs)
            job->removeChangeListener(this);
        activeJobs.clear();
    }

    void addFileToQueue(const juce::File& file)
    {
        // Cria um novo UploadJob e o adiciona ao pool.
        // O pool gerenciará a execução em uma thread de background.
        auto* newJob = new UploadJob(file, nextJobId++);
        newJob->addChangeListener(this); // O UploadManager escutará este job

        // Adiciona o job ao pool. O 'true' indica que o pool assume a propriedade do job.
        pool.addJob(newJob, true);
        
        // Adiciona o job à lista de jobs ativos para rastreamento
        juce::ScopedLock lock(activeJobsLock);
        activeJobs.add(newJob);

        DBG("File added to queue: " << file.getFileName() << ", Total active jobs: " << activeJobs.size());
        sendChangeMessage(); // Notifica a UI que a fila foi atualizada (novo arquivo adicionado)
    }

    // Implementação do ChangeListener para receber notificações dos UploadJobs
    void changeListenerCallback(juce::ChangeBroadcaster* source) override
    {
        if (auto* job = dynamic_cast<UploadJob*>(source))
        {
            // Este método é chamado quando um UploadJob termina (sucesso ou falha).
            // Ele será chamado na Thread de UI (Message Thread) porque o sendChangeMessage() do job
            // é processado pelo MessageManager na Thread de UI.
            DBG("UploadJob finished: " << job->getFile().getFileName() << ", Status: " << (int)job->getStatus());

            // Remove o job da lista de jobs ativos
            juce::ScopedLock lock(activeJobsLock);
            activeJobs.removeObject(job);

            // Notifica a UI que o status de um upload mudou ou um job terminou.
            // A UI pode então atualizar sua exibição (ex: remover item da lista, mostrar status).
            sendChangeMessage();
        }
    }

    // Métodos para a UI consultar o estado da fila
    int getNumActiveUploads() const { return pool.getNumJobs(); }
    const juce::Array<UploadJob*>& getActiveJobs() const { return activeJobs; }

private:
    juce::ThreadPool pool;
    std::atomic<int> nextJobId; // Para dar IDs únicos aos jobs
    juce::Array<UploadJob*> activeJobs; // Mantém uma lista dos jobs atualmente ativos/pendentes
    juce::CriticalSection activeJobsLock; // Protege o acesso a activeJobs

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UploadManager)
};
```

### 3.3. `MainComponent`: Integrando Drag and Drop e UI

O componente principal da sua aplicação (ou qualquer componente onde você deseja aceitar `drag and drop`) deve herdar de `juce::FileDragAndDropTarget` e `juce::ChangeListener` (para receber notificações do `UploadManager`).

```cpp
// MainComponent.h
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UploadManager.h"

class MainComponent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      public juce::ChangeListener
{
public:
    MainComponent()
    {
        // Adiciona o UploadManager como ChangeListener para receber atualizações da fila
        uploadManager.addChangeListener(this);
        setSize(600, 400);
    }

    ~MainComponent() override
    {
        uploadManager.removeChangeListener(this);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
        g.setColour(juce::Colours::white);
        g.setFont(18.0f);

        juce::String statusText = "Arraste arquivos de áudio aqui!\n";
        statusText << "Uploads ativos: " << uploadManager.getNumActiveUploads();

        // Exibir status de cada job
        juce::ScopedLock lock(uploadManager.activeJobsLock); // Protege o acesso à lista de jobs
        for (auto* job : uploadManager.getActiveJobs())
        {
            statusText << "\n - " << job->getFile().getFileName() << " [Status: ";
            switch (job->getStatus())
            {
                case UploadJob::Status::Pending: statusText << "Pendente"; break;
                case UploadJob::Status::InProgress: statusText << "Em Andamento"; break;
                case UploadJob::Status::CompletedSuccess: statusText << "Concluído (Sucesso)"; break;
                case UploadJob::Status::CompletedFailure: statusText << "Concluído (Falha)"; break;
            }
            statusText << "]";
        }

        g.drawFittedText(statusText, getLocalBounds(), juce::Justification::centred, 10);
    }

    void resized() override
    {
        // Layout de componentes da UI aqui
    }

    // --- Implementação de juce::FileDragAndDropTarget ---
    bool isInterestedInFileDrag(const juce::StringArray& files) override
    {
        // Verifica se todos os arquivos são de áudio (exemplo simples)
        for (const auto& file : files)
        {
            if (!juce::File(file).has  FileExtension(".wav") &&
                !juce::File(file).hasFileExtension(".mp3"))
            {
                return false; // Não estamos interessados se não for .wav ou .mp3
            }
        }
        return true; // Sim, estamos interessados!
    }

    void filesDropped(const juce::StringArray& files, int x, int y) override
    {
        // ESTE É O PONTO CRÍTICO: APENAS ENFILEIRAR, NUNCA PROCESSAR AQUI!
        for (const auto& filePath : files)
        {
            uploadManager.addFileToQueue(juce::File(filePath));
        }
        repaint(); // Força a UI a redesenhar para mostrar os novos itens na fila
    }

    // --- Implementação de juce::ChangeListener ---
    void changeListenerCallback(juce::ChangeBroadcaster* source) override
    {
        // Este método é chamado na Thread de UI (Message Thread) quando o UploadManager
        // ou um UploadJob (via UploadManager) envia uma notificação.
        // É seguro atualizar a UI aqui.
        if (source == &uploadManager)
        {
            DBG("UploadManager notified UI. Repainting...");
            repaint(); // Redesenha a UI para refletir o estado atual da fila
        }
        // Se você quiser notificações mais granulares de cada job, pode adicionar
        // o MainComponent como ChangeListener diretamente aos UploadJobs também,
        // mas o UploadManager já agrega isso para a fila geral.
    }

private:
    UploadManager uploadManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
```

## 4. Considerações Adicionais e Melhorias

*   **Tratamento de Erros**: A lógica de `performUpload` no `UploadJob` deve incluir tratamento robusto de erros (falhas de rede, arquivos inválidos, etc.). O `Status::CompletedFailure` já prevê isso.
*   **Progresso do Upload**: Para exibir uma barra de progresso individual para cada upload, o `UploadJob` precisaria de um mecanismo para reportar o progresso (ex: um `std::atomic<float>` para porcentagem) e o `UploadManager` ou a UI precisaria consultar esse valor periodicamente (talvez via um `juce::Timer` na UI thread).
*   **Remoção de Jobs**: Implementar a capacidade de cancelar uploads em andamento ou remover jobs da fila antes de iniciar. Isso exigiria métodos adicionais no `UploadManager` e no `UploadJob` (`signalJobShouldExit()`).
*   **Persistência**: Se a aplicação precisar lembrar dos uploads após ser fechada, seria necessário um mecanismo de persistência para a fila.
*   **Feedback Visual**: Melhorar o feedback visual para o usuário, como mudar a cor da área de `drag and drop` quando arquivos válidos são arrastados sobre ela (`fileDragEnter`, `fileDragExit`).
*   **Limpeza de Memória**: O `juce::ThreadPool` assume a propriedade dos `ThreadPoolJob`s quando `addJob(job, true)` é chamado, liberando-os automaticamente. No entanto, é importante garantir que os `ChangeListeners` sejam removidos corretamente para evitar *dangling pointers*.
*   **Testes**: Testar exaustivamente o comportamento com diferentes números de arquivos, tamanhos e condições de rede para garantir a robustez.

Com esta arquitetura, a Thread de UI permanece responsiva, independentemente do número de arquivos arrastados ou do tempo que leva para cada upload ser concluído, resolvendo o problema de travamento em drops sequenciais. [1] [2] [3]

## 5. Referências

1.  [JUCE: juce::ThreadPool Class Reference](https://docs.juce.com/master/classjuce_1_1ThreadPool.html)
2.  [JUCE: juce::FileDragAndDropTarget Class Reference](https://docs.juce.com/master/classjuce_1_1FileDragAndDropTarget.html)
3.  [JUCE: juce::ChangeBroadcaster Class Reference](https://docs.juce.com/master/classjuce_1_1ChangeBroadcaster.html)
