#include "companion/http/CompanionApi.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "board/BoardStorage.h"
#include "companion/serial/CompanionBufferedRequest.h"
#include "companion/http/CompanionUpload.h"
#include "library/CoverStoreSd.h"
#include "logging/Logger.h"
#include "reader/ReadingLoop.h"
#include "storage/fs/StorageFiles.h"
#include "storage/fs/StoragePaths.h"
#include "library/IndexedBook.h"
#include "library/ReadingProgress.h"
#include "text/AsciiText.h"

namespace {

    namespace api = companion::api;
    constexpr size_t kMaxBookUploadBytes = 256UL * 1024UL * 1024UL;

    [[nodiscard]] api::HttpError bookInstallError(std::error_code error) {
        if (error == std::errc::file_exists) {
            return api::httpError(HTTP_CODE_CONFLICT, "already_exists", "A library item with that name already exists",
                                  "name");
        }
        return api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error", "Book could not be installed");
    }

    // The book's saved position, or null. Not inlined: its frame must be gone before the JSON is built.
    [[gnu::noinline]] std::unique_ptr<reading::State> storedState(std::string_view path,
                                                                  const reading::BookIdentity& identity) {
        auto state = ReadingProgress::readBookState(path, identity);
        return state ? std::make_unique<reading::State>(std::move(*state)) : nullptr;
    }

    std::expected<void, std::error_code> appendBookUpload(void* context, std::span<const uint8_t> bytes) {
        return static_cast<IndexedBook::Builder*>(context)->append(bytes);
    }

} // namespace

esp_err_t CompanionApi::handleLibrary(httpd_req_t* request) {
    if (request == nullptr || request->handle == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto* self = static_cast<CompanionApi*>(httpd_get_global_user_ctx(request->handle));
    if (self == nullptr) return ESP_ERR_INVALID_STATE;
    const std::lock_guard operationLock{self->operationsMutex_};
    if (!self->active())
        return ESP_ERR_INVALID_STATE;
    if (!self->browserOriginAllowed(*request))
        return self->sendError(*request, api::httpError(HTTP_CODE_FORBIDDEN, "origin_forbidden", "This browser origin is not allowed"));
    if (request->content_len != 0) {
        return self->sendError(*request, api::httpError(HTTP_CODE_BAD_REQUEST, "unexpected_body",
                                                        "This endpoint does not accept a request body", std::nullopt,
                                                        api::ConnectionPolicy::Close));
    }
    return self->sendLibrary(*request);
}

esp_err_t CompanionApi::handleLibraryInstall(httpd_req_t* request) {
    if (request == nullptr || request->handle == nullptr)
        return ESP_ERR_INVALID_ARG;
    auto* self = static_cast<CompanionApi*>(httpd_get_global_user_ctx(request->handle));
    if (self == nullptr) return ESP_ERR_INVALID_STATE;
    const std::lock_guard operationLock{self->operationsMutex_};
    if (!self->active())
        return ESP_ERR_INVALID_STATE;
    if (!self->browserOriginAllowed(*request))
        return self->sendError(*request, api::httpError(HTTP_CODE_FORBIDDEN, "origin_forbidden", "This browser origin is not allowed"));

    auto response = self->installLibraryItem(*request);
    if (!response)
        return self->sendError(*request, std::move(response.error()));
    return self->sendJson(*request, HTTP_CODE_CREATED, *response);
}

esp_err_t CompanionApi::sendLibrary(httpd_req_t& request) {
    // esp_http_server retains header value pointers until the first chunk is sent.
    const auto origin = requestOrigin(request);
    if (const esp_err_t error = setBrowserResponseHeaders(request, origin); error != ESP_OK)
        return error;
    if (const esp_err_t error = httpd_resp_set_hdr(&request, "Cache-Control", "no-store"); error != ESP_OK)
        return error;
    const std::string status = api::httpStatusLine(HTTP_CODE_OK);
    if (const esp_err_t error = httpd_resp_set_status(&request, status.c_str()); error != ESP_OK)
        return error;
    if (const esp_err_t error = httpd_resp_set_type(&request, "application/json"); error != ESP_OK)
        return error;
    if (const esp_err_t error = httpd_resp_send_chunk(&request, "[", 1); error != ESP_OK)
        return error;

    size_t sent = 0;
    for (size_t index = 0; index < storage_.books().size(); ++index) {
        auto json = encodeBook(index);
        if (!json) {
            ESP_LOGE("companion", "library item %u encode failed", static_cast<unsigned>(index));
            return ESP_FAIL;
        }
        if (sent != 0) {
            if (const esp_err_t error = httpd_resp_send_chunk(&request, ",", 1); error != ESP_OK)
                return error;
        }
        if (const esp_err_t error = httpd_resp_send_chunk(&request, json->data(), static_cast<ssize_t>(json->size()));
            error != ESP_OK) {
            return error;
        }
        ++sent;
    }
    if (const esp_err_t error = httpd_resp_send_chunk(&request, "]", 1); error != ESP_OK)
        return error;
    ESP_LOGI("companion", "library response items=%u", static_cast<unsigned>(sent));
    return httpd_resp_send_chunk(&request, nullptr, 0);
}

companion::api::Result<std::string> CompanionApi::encodeBook(size_t index, const BookMetadata* availableMetadata,
                                                             const reading::BookIdentity* availableIdentity) {
    const BookLibrary::Entry* entry = storage_.book(index);
    if (entry == nullptr || entry->bytes > std::numeric_limits<uint32_t>::max()) {
        return std::unexpected(api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                              "Book could not be read"));
    }

    // This runs on the loop task for USB requests: what is big lives on the heap, and reading the card and building the
    // JSON are separate calls, so their frames are never on the stack at the same time.
    std::unique_ptr<BookMetadata> storedMetadata;
    const BookMetadata* metadata = availableMetadata;
    const reading::BookIdentity* identity = availableIdentity;
    std::optional<reading::BookIdentity> storedIdentity;
    std::unique_ptr<reading::State> storedReading;
    const reading::State* reading = nullptr;
    const ReadingSession& session = readerScreen_.session;
    if (session.sourcePath() == entry->path) {
        metadata = &session.metadata;
        reading = &session.state;
        identity = &readerScreen_.store.identity();
    } else if (metadata == nullptr || identity == nullptr) {
        storedMetadata = std::make_unique<BookMetadata>();
        metadata = metadata == nullptr ? storedMetadata.get() : metadata;
        if (identity == nullptr) {
            storedIdentity = storage_.readBookMetadata(index, *storedMetadata);
            identity = storedIdentity ? &*storedIdentity : nullptr;
        }
    }
    if (reading == nullptr && identity != nullptr) {
        storedReading = storedState(entry->path, *identity);
        reading = storedReading.get();
    }
    return encodeBookJson(*entry, *metadata, identity, reading);
}

companion::api::Result<std::string> CompanionApi::encodeBookJson(const BookLibrary::Entry& bookEntry,
                                                                 const BookMetadata& bookMeta,
                                                                 const reading::BookIdentity* identity,
                                                                 const reading::State* reading) {
    const BookLibrary::Entry* entry = &bookEntry;
    const BookMetadata* metadata = &bookMeta;
    const std::string id = BookLibrary::id(*entry);
    const std::string_view name = BookLibrary::relativeName(*entry);
    auto scripts = UnicodeText::scriptTags(metadata->scriptMask);
    auto languages = api::bookLanguages(*metadata);
    const auto bookMetadata = glz::obj{"title",       entry->title,      "author",
                                       entry->author, "wordCount",       identity == nullptr ? 0U : identity->wordCount,
                                       "locale",      metadata->locale,  "scripts",
                                       scripts,       "languages",       languages,
                                       "chapters",    metadata->chapters};
    if (reading != nullptr) {
        const auto response =
            glz::obj{"id",
                     id,
                     "name",
                     name,
                     "bytes",
                     entry->bytes,
                     "metadata",
                     bookMetadata,
                     "reading",
                     glz::obj{"wordIndex", reading->wordIndex, "languageFonts", reading->overrides.languageFonts}};
        return encodeResponse(response);
    }
    const auto response =
        glz::obj{"id", id, "name", name, "bytes", entry->bytes, "metadata", bookMetadata, "reading", nullptr};
    return encodeResponse(response);
}

// Receives, indexes and installs the book. Separate from the answer (installLibraryItem) so the builder and the upload
// are off the stack when the answer reads the card.
auto CompanionApi::receiveLibraryItem(httpd_req_t& request) -> companion::api::Result<std::unique_ptr<ReceivedBook>> {
    if (request.content_len == 0) {
        return std::unexpected(companion::api::httpError(HTTP_CODE_BAD_REQUEST, "missing_upload",
                                                         "Book file is required", "file"));
    }
    if (request.content_len > kMaxBookUploadBytes) {
        return std::unexpected(companion::api::httpError(HTTP_CODE_PAYLOAD_TOO_LARGE, "payload_too_large",
                                                         "Book is too large", "file",
                                                         companion::api::ConnectionPolicy::Close));
    }

    auto requestedName = requiredQueryParameter(request, "name", "Book filename is required");
    if (!requestedName)
        return std::unexpected(companion::api::closeConnection(std::move(requestedName.error())));

    std::string filename = StoragePaths::sanitizeFilename(*requestedName);
    if (filename.empty()) {
        return std::unexpected(companion::api::httpError(HTTP_CODE_BAD_REQUEST, "invalid_field",
                                                         "Book filename is invalid", "name",
                                                         companion::api::ConnectionPolicy::Close));
    }
    if (StoragePaths::hasConvertibleDocumentExtension(filename)) {
        return std::unexpected(companion::api::httpError(
            HTTP_CODE_BAD_REQUEST, "invalid_field", "Convert EPUB or PDF books to RSVP before uploading", "name",
            companion::api::ConnectionPolicy::Close));
    }
    if (!StoragePaths::hasRsvpExtension(filename) && !StoragePaths::hasTextExtension(filename)) {
        filename += ".rsvp";
    }

    std::string category = queryParameter(request, "category").value_or("");
    std::ranges::transform(category, category.begin(), AsciiText::toLower);
    const char* targetDirectory =
        category == "article" ? StoragePaths::kArticleFilesPath : StoragePaths::kBookFilesPath;

    for (const char* directory:
         {StoragePaths::kLibraryPath, StoragePaths::kBookFilesPath, StoragePaths::kArticleFilesPath}) {
        if (auto created = StorageFiles::ensureDirectory(directory); !created) {
            return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                                             "Library folder unavailable: " + created.error().message(),
                                                             std::nullopt, companion::api::ConnectionPolicy::Close));
        }
    }

    const std::string finalPath = std::string{targetDirectory} + "/" + filename;
    IndexedBook::Builder builder{Board::Storage::filesystem(), finalPath, static_cast<uint32_t>(request.content_len),
                                 StoragePaths::hasRsvpExtension(filename)};
    if (auto begun = builder.begin(); !begun) {
        Logger::failure("companion", "begin book index", finalPath.c_str(), begun.error());
        return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "index_error",
                                                         builder.failure(), "file",
                                                         companion::api::ConnectionPolicy::Close));
    }
    auto upload = companion::TemporaryUpload::receive(request, Board::Storage::filesystem(), finalPath + ".tmp",
                                                      kMaxBookUploadBytes, "Book", appendBookUpload, &builder);
    if (!upload)
        return std::unexpected(std::move(upload.error()));
    if (auto finished = builder.finish(); !finished) {
        Logger::failure("companion", "finish book index", finalPath.c_str(), finished.error());
        return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "index_error",
                                                         builder.failure(), "file",
                                                         companion::api::ConnectionPolicy::Close));
    }

    auto installed = storage_.installBook(upload->path(), finalPath);
    if (!installed) {
        Logger::failure("companion", "install book", upload->path().c_str(), finalPath.c_str(), installed.error());
        return std::unexpected(bookInstallError(installed.error()));
    }
    if (auto committed = builder.commit(); !committed) {
        Logger::failure("companion", "commit book index", finalPath.c_str(), committed.error());
        if (auto rollback = storage_.removeBook(finalPath); !rollback)
            Logger::failure("companion", "rollback book install", finalPath.c_str(), rollback.error());
        return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "index_error",
                                                         builder.failure(), "file"));
    }

    auto received = std::make_unique<ReceivedBook>();
    received->path = finalPath;
    received->identity = builder.header().identity;
    received->metadata = builder.takeMetadata();
    return received;
}

companion::api::Result<std::string> CompanionApi::installLibraryItem(httpd_req_t& request) {
    auto received = receiveLibraryItem(request);
    if (!received)
        return std::unexpected(std::move(received.error()));
    const std::string& finalPath = (*received)->path;

    libraryScreen_.invalidate();
    const int index = storage_.findBook(finalPath);
    if (index < 0) {
        if (auto rollback = storage_.removeBook(finalPath); !rollback) {
            Logger::failure("companion", "rollback book install", finalPath.c_str(), rollback.error());
        }
        libraryScreen_.invalidate();
        return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                                         "Book is missing from the library"));
    }
    auto response = encodeBook(static_cast<size_t>(index), &(*received)->metadata, &(*received)->identity);
    const BookLibrary::Entry* book = storage_.book(static_cast<size_t>(index));
    if (response && book != nullptr) {
        const std::string location = "/api/v2/library/" + BookLibrary::id(*book);
        if (auto* buffered = companion::bufferedRequest(request)) {
            buffered->location = location;
            return response;
        }
        if (httpd_resp_set_hdr(&request, "Location", location.c_str()) == ESP_OK)
            return response;
    }

    if (auto rollback = storage_.removeBook(finalPath); !rollback)
        Logger::failure("companion", "rollback book response", finalPath.c_str(), rollback.error());
    libraryScreen_.invalidate();
    if (!response)
        return response;
    return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                                     "Book response could not be prepared"));
}

companion::api::Result<> CompanionApi::deleteLibraryItem(httpd_req_t& request) {
    auto id = routeId(request, "/api/v2/library/");
    if (!id)
        return std::unexpected(std::move(id.error()));

    const auto index = findBookIndex(*id);
    if (!index) {
        return std::unexpected(companion::api::httpError(HTTP_CODE_NOT_FOUND, "book_not_found", "Book not found",
                                                         "id"));
    }
    const std::string bookPath = storage_.books()[*index].path;
    if (readerScreen_.session.sourcePath() == bookPath) {
        if (queryParameter(request, "force") != "true") {
            return std::unexpected(companion::api::httpError(HTTP_CODE_CONFLICT, "resource_in_use",
                                                             "This book is open. Confirm deletion to close it and remove it", "id"));
        }
        readerScreen_.closeBook();
    }

    return storage_.removeBook(bookPath)
        .transform_error([&bookPath](std::error_code error) {
            Logger::failure("companion", "delete book", bookPath.c_str(), error);
            return companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                             "Book could not be deleted");
        })
        .transform([this, &bookPath] {
            libraryScreen_.invalidate();
            ESP_LOGD("companion", "deleted %s", bookPath.c_str());
        });
}

std::optional<size_t> CompanionApi::findBookIndex(std::string_view id) const {
    for (size_t index = 0; index < storage_.books().size(); ++index) {
        if (BookLibrary::id(storage_.books()[index]) == id)
            return index;
    }
    return std::nullopt;
}

// Lume covers: PUT stores/replaces the source image (JPEG or PNG) next to the book and drops the
// thumbnail cache; the library rebuilds it in the background. DELETE returns to the stand-in.
companion::api::Result<> CompanionApi::putBookCover(httpd_req_t& request) {
    auto id = routeId(request, "/api/v2/library/", "/cover");
    if (!id)
        return std::unexpected(std::move(id.error()));
    const auto index = findBookIndex(*id);
    if (!index)
        return std::unexpected(companion::api::httpError(HTTP_CODE_NOT_FOUND, "book_not_found", "Book not found", "id"));
    auto body = readBody(request, covers::kMaxUploadBytes, "Cover exceeds 2 MB");
    if (!body)
        return std::unexpected(std::move(body.error()));
    const std::span<const uint8_t> bytes{reinterpret_cast<const uint8_t*>(body->data()), body->size()};
    const covers::Format format = covers::sniff(bytes);
    if (format == covers::Format::Unknown)
        return std::unexpected(companion::api::httpError(HTTP_CODE_BAD_REQUEST, "invalid_field",
                                                         "Cover must be a JPEG or PNG image", "body"));
    const std::string bookPath = storage_.books()[*index].path;
    covers::CoverStore store(covers::sdIo());
    if (auto stored = store.replaceSource(bookPath, format, bytes); !stored) {
        ESP_LOGW("companion", "cover %s: %s", bookPath.c_str(), stored.error().c_str());
        return std::unexpected(companion::api::httpError(HTTP_CODE_INTERNAL_SERVER_ERROR, "storage_error",
                                                         "Cover could not be saved"));
    }
    libraryScreen_.invalidate();
    return {};
}

companion::api::Result<> CompanionApi::deleteBookCover(httpd_req_t& request) {
    auto id = routeId(request, "/api/v2/library/", "/cover");
    if (!id)
        return std::unexpected(std::move(id.error()));
    const auto index = findBookIndex(*id);
    if (!index)
        return std::unexpected(companion::api::httpError(HTTP_CODE_NOT_FOUND, "book_not_found", "Book not found", "id"));
    covers::CoverStore store(covers::sdIo());
    store.removeFor(storage_.books()[*index].path);
    libraryScreen_.invalidate();
    return {};
}
