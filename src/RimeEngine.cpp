#include "RimeEngine.h"

// The default ctor is `= default` in the header; members are value-initialized
// there and the rime session is created lazily in init(), so there is nothing
// to set up. The destructor is the only member function defined out-of-line.

RimeEngine::~RimeEngine()
{
    // Release the process-wide rime state on teardown. shutdown() is
    // idempotent (guards on null), so it is safe to call here even if the
    // user already called it explicitly.
    shutdown();
}

RimeEngine &RimeEngine::instance()
{
    static RimeEngine engine;  // function-local static in a member fn -> private ctor OK
    return engine;
}

bool RimeEngine::init(const QString &sharedDataDir, const QString &userDataDir)
{
    if (m_api != nullptr)
        return true;  // already initialised

    m_traits = std::make_unique<rime_traits_t>();
    m_appName = std::make_unique<std::string>("rime.somcokeyboard");
    m_sharedDir = std::make_unique<std::string>(sharedDataDir.toUtf8().constData());
    m_userDir = std::make_unique<std::string>(userDataDir.toUtf8().constData());

    RimeApi *api = rime_get_api();
    if (api == nullptr)
        return false;

    rime_traits_t &traits = *m_traits;
    RIME_STRUCT_INIT(rime_traits_t, traits);
    traits.app_name = m_appName->c_str();
    traits.shared_data_dir = m_sharedDir->c_str();
    traits.user_data_dir = m_userDir->c_str();
    traits.distribution_name = "SomcoKeyboard";
    traits.distribution_code_name = "somcokeyboard";
    traits.distribution_version = "1.0";
    traits.modules = nullptr;

    api->setup(&traits);
    api->initialize(&traits);
    if (api->start_maintenance(False))
        api->join_maintenance_thread();

    m_session = api->create_session();
    m_api = api;
    return m_session != 0;
}

bool RimeEngine::isInitialized() const
{
    return m_api != nullptr && m_session != 0;
}

void RimeEngine::processChar(char c)
{
    if (!m_api || m_session == 0)
        return;
    m_api->process_key(m_session, (int)(unsigned char)c, 0);
}

QString RimeEngine::commit()
{
    if (!m_api || m_session == 0)
        return {};
    if (!m_api->commit_composition(m_session))
        return {};
    RIME_STRUCT(RimeCommit, cm);
    if (!m_api->get_commit(m_session, &cm))
    {
        m_api->free_commit(&cm);
        return {};
    }
    QString out = cm.text ? QString::fromUtf8(cm.text) : QString();
    m_api->free_commit(&cm);
    return out;
}

void RimeEngine::cancel()
{
    if (m_api && m_session)
        m_api->clear_composition(m_session);
}

QString RimeEngine::select(int pageIndex)
{
    if (!m_api || m_session == 0)
        return {};
    if (pageIndex < 0)
        return {};
    if (!m_api->select_candidate_on_current_page(m_session, (size_t)pageIndex))
        return {};
    return commit();
}

bool RimeEngine::page(int delta)
{
    if (!m_api || m_session == 0 || delta == 0)
        return false;
    // X11 keysyms: XK_Prior (Page_Up) / XK_Next (Page_Down). The Selector
    // processor in librime 1.5.3 handles both directly.
    const int keycode = delta < 0 ? 0xff55 : 0xff56;
    return m_api->process_key(m_session, keycode, 0) != 0;
}

QString RimeEngine::resimulate(const QString &newPinyin)
{
    if (!m_api || m_session == 0)
        return {};
    m_api->clear_composition(m_session);
    if (!newPinyin.isEmpty())
        m_api->simulate_key_sequence(m_session, newPinyin.toUtf8().constData());
    return {};
}

QString RimeEngine::preedit() const
{
    return snapshot().preedit;
}

bool RimeEngine::hasComposition() const
{
    return snapshot().composing;
}

int RimeEngine::highlightedIndex() const
{
    return snapshot().highlighted;
}

int RimeEngine::numCandidates() const
{
    return snapshot().numCandidates;
}

int RimeEngine::pageSize() const
{
    return snapshot().pageSize;
}

QString RimeEngine::selectKeys() const
{
    return snapshot().selectKeys;
}

QList<QVariant> RimeEngine::candidates() const
{
    return snapshot().candidates;
}

QString RimeEngine::schemaId() const
{
    return snapshot().schemaId;
}

QString RimeEngine::schemaName() const
{
    return snapshot().schemaName;
}

void RimeEngine::shutdown()
{
    if (m_api && m_session)
        m_api->destroy_session(m_session);
    if (m_api)
    {
        m_api->finalize();
        m_api = nullptr;
        m_session = 0;
    }
}

RimeEngine::Snapshot RimeEngine::snapshot() const
{
    Snapshot s;
    if (!m_api || m_session == 0)
        return s;

    RimeContext ctx;
    RIME_STRUCT_INIT(RimeContext, ctx);
    RimeStatus status;
    RIME_STRUCT_INIT(RimeStatus, status);

    bool gotCtx = m_api->get_context(m_session, &ctx);
    bool gotStatus = m_api->get_status(m_session, &status);

    if (gotStatus)
    {
        s.schemaId = status.schema_id ? QString::fromUtf8(status.schema_id) : QString();
        s.schemaName = status.schema_name ? QString::fromUtf8(status.schema_name) : QString();
        s.composing = status.is_composing != 0;
    }
    if (gotCtx && ctx.composition.length > 0)
        s.preedit = ctx.composition.preedit ? QString::fromUtf8(ctx.composition.preedit) : QString();

    if (gotCtx)
    {
        s.pageSize = ctx.menu.page_size;
        s.pageNumber = ctx.menu.page_no;
        s.isLastPage = ctx.menu.is_last_page != 0;
        s.numCandidates = ctx.menu.num_candidates;
        s.highlighted = ctx.menu.highlighted_candidate_index;
        s.selectKeys = ctx.menu.select_keys ? QString::fromLatin1(ctx.menu.select_keys) : QString();

        const int n = qMin(ctx.menu.page_size, ctx.menu.num_candidates);

        // Vendored librime 1.5.3 never populates menu.select_keys, so synthesize
        // the conventional "12345" page keys (one per visible candidate) to
        // keep digit selection working. If a future rime build does provide
        // select_keys, that string wins.
        if (s.selectKeys.isEmpty() && n > 0)
        {
            s.selectKeys.clear();
            for (int i = 0; i < n; ++i)
                s.selectKeys.append(QChar('1' + i));
        }

        for (int i = 0; i < n; ++i)
        {
            const RimeCandidate *c = ctx.menu.candidates + i;
            QVariantMap m;
            m["text"] = QString::fromUtf8(c->text ? c->text : "");
            m["comment"] = QString::fromUtf8(c->comment ? c->comment : "");
            s.candidates << m;
        }
    }

    m_api->free_context(&ctx);
    m_api->free_status(&status);
    return s;
}
