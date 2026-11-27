// SPDX-License-Identifier: GPL-3.0-only
// Included in the editor namespace. This adapter only reads immutable worker
// snapshots and submits requests; it never transfers, hashes or installs files.
    namespace ManagerUI=SettingsPanels::MapManagerUI;
    namespace ManagerText=SettingsPanels::MapManagerText;
    namespace MapManager=::Chimera::Maps;
    ManagerUI::View manager_view=ManagerUI::View::Local;
    ManagerUI::View manager_download_view=ManagerUI::View::Catalog;
    ManagerUI::Filter manager_filter=ManagerUI::Filter::All;
    ManagerUI::Sort manager_sort=ManagerUI::Sort::Name;
    std::string manager_query,manager_installed_query;
    std::wstring manager_search_buffer,manager_installed_search_buffer;
    std::set<std::string> manager_selected_entries,manager_selected_removals;
    bool manager_search_active=false,manager_search_select_all=false;
    std::shared_ptr<const ::Chimera::Maps::Snapshot> manager_snapshot;
    std::vector<std::size_t> manager_entries,manager_installed_entries;
    std::size_t manager_catalog_page=0,manager_download_page=0,manager_installed_page=0;
    std::string manager_entry_id,manager_job_id,manager_installed_id;
    std::vector<std::size_t> manager_collection_entries;
    std::size_t manager_collections_page=0,manager_members_page=0;
    std::optional<std::size_t> manager_collection_member;
    std::string manager_collection_id;
    unsigned manager_collection_filter=0;
    bool manager_collections_started=false;
    ManagerUI::RemoveConfirmation manager_remove_confirmation;
    constexpr std::array collection_kinds{MapManager::CollectionKind::campaign,MapManager::CollectionKind::firefight,
        MapManager::CollectionKind::multiplayer};
    constexpr bool manager_row_action(int id) noexcept {
        return id>=ManagerRowBase && id<ManagerRowBase+static_cast<int>(ManagerUI::maximum_rows);
    }
    const MapManager::Collection *manager_collection() noexcept {
        if(manager_snapshot && !manager_collection_id.empty()) {
            const auto &collections=manager_snapshot->collections();
            const auto group=std::find_if(collections.begin(),collections.end(),[](const auto &entry){return entry.id==manager_collection_id;});
            if(group!=collections.end())return &*group;
        }
        return nullptr;
    }
    void manager_scroll_rows(int step) noexcept {
        if(!manager_snapshot)return;
        auto scroll=[&](std::size_t &first,std::size_t count,bool members=false) {
            const auto rows=ManagerUI::visible_rows(manager_view,panel_height(),members);
            const auto next=ManagerUI::scroll_rows(first,count,rows,step);
            if(first==next)return;
            first=next;
            manager_remove_confirmation.clear();
            r.controls.clear();
        };
        using View=ManagerUI::View;
        switch(manager_view) {
            case View::Catalog:scroll(manager_catalog_page,manager_entries.size());break;
            case View::Installed:scroll(manager_installed_page,manager_installed_entries.size());break;
            case View::Downloads:scroll(manager_download_page,manager_snapshot->jobs.size());break;
            case View::Collections:
                if(const auto *group=manager_collection())scroll(manager_members_page,group->members.size(),true);
                else scroll(manager_collections_page,manager_collection_entries.size());
                break;
            default:break;
        }
    }
    void manager_clamp_pages() noexcept {
        if(!manager_snapshot)return;
        using View=ManagerUI::View;
        const auto height=panel_height();
        manager_catalog_page=ManagerUI::clamp_page(manager_catalog_page,manager_entries.size(),ManagerUI::visible_rows(View::Catalog,height));
        manager_download_page=ManagerUI::clamp_page(manager_download_page,manager_snapshot->jobs.size(),ManagerUI::visible_rows(View::Downloads,height));
        manager_installed_page=ManagerUI::clamp_page(manager_installed_page,manager_installed_entries.size(),ManagerUI::visible_rows(View::Installed,height));
        manager_collections_page=ManagerUI::clamp_page(manager_collections_page,manager_collection_entries.size(),ManagerUI::visible_rows(View::Collections,height));
        if(const auto *group=manager_collection())
            manager_members_page=ManagerUI::clamp_page(manager_members_page,group->members.size(),ManagerUI::visible_rows(View::Collections,height,true));
    }
    void manager_sync_collections() {
        const auto &collections=manager_snapshot->collections();
        manager_collection_entries.clear();
        for(std::size_t i=0;i<collections.size();++i)
            if(!manager_collection_filter || collections[i].kind==collection_kinds[manager_collection_filter-1])
                manager_collection_entries.push_back(i);
        if(const auto *group=manager_collection()) {
            if(manager_collection_member && *manager_collection_member>=group->members.size())manager_collection_member.reset();
        }else {
            manager_collection_id.clear();
            manager_members_page=0;
            manager_collection_member.reset();
        }
        if(manager_view==ManagerUI::View::Collections)r.controls.clear();
    }
    void manager_sync(bool force=false) {
        auto next=::Chimera::Maps::snapshot();
        if(!next)return;
        if(!force && manager_snapshot && next->generation==manager_snapshot->generation)return;
        const bool catalog_changed=force || !manager_snapshot || manager_snapshot->catalog_revision!=next->catalog_revision;
        const bool installed_changed=force || !manager_snapshot || manager_snapshot->installed_revision!=next->installed_revision;
        const bool collections_changed=force || !manager_snapshot || manager_snapshot->collection_revision!=next->collection_revision;
        const bool local_catalog_changed=!manager_snapshot || manager_snapshot->signed_collection_serial!=next->signed_collection_serial;
        bool jobs_changed=!manager_snapshot || manager_snapshot->jobs.size()!=next->jobs.size();
        if(!jobs_changed)for(std::size_t i=0;i<next->jobs.size();++i)if(manager_snapshot->jobs[i].id!=next->jobs[i].id){jobs_changed=true;break;}
        manager_snapshot=std::move(next);
        if(local_catalog_changed && manager_view==ManagerUI::View::Local && r.tab==PanelTab::Content) {
            content_view(true);
            r.controls.clear();
        }
        if(collections_changed)manager_sync_collections();
        if(catalog_changed) {
            manager_entries.clear();
            for(std::size_t i=0;i<manager_snapshot->catalog().size();++i) {
                const auto &entry=manager_snapshot->catalog()[i];
                if(ManagerUI::matches(entry.installed,entry.downloadable,manager_filter) && ManagerUI::search_match(entry.title,entry.map_name,manager_query))manager_entries.push_back(i);
            }
            std::stable_sort(manager_entries.begin(),manager_entries.end(),[](auto a,auto b){return ManagerUI::less_entry(manager_snapshot->catalog()[a],manager_snapshot->catalog()[b],manager_sort);});
            for(auto selected=manager_selected_entries.begin();selected!=manager_selected_entries.end();) {
                const auto found=std::find_if(manager_snapshot->catalog().begin(),manager_snapshot->catalog().end(),[&](const auto &entry){return entry.id==*selected && entry.downloadable && !entry.installed;});
                if(found==manager_snapshot->catalog().end())selected=manager_selected_entries.erase(selected);else ++selected;
            }
        }
        // A click must never select a new row under stale visual hitboxes after
        // a filter/install/catalog change. Progress-only snapshots keep them.
        if((catalog_changed && manager_view==ManagerUI::View::Catalog)||(jobs_changed && manager_view==ManagerUI::View::Downloads))r.controls.clear();
        if(installed_changed) {
            if(!force)manager_selected_removals.clear();
            manager_installed_entries.clear();
            for(std::size_t i=0;i<manager_snapshot->installed().size();++i) {
                const auto &entry=manager_snapshot->installed()[i];
                if(ManagerUI::search_match(entry.title,entry.map_name,manager_installed_query))
                    manager_installed_entries.push_back(i);
            }
            manager_remove_confirmation.clear();
            if(manager_view==ManagerUI::View::Installed)r.controls.clear();
        }
        const auto selected=std::find_if(manager_entries.begin(),manager_entries.end(),[](auto index){return manager_snapshot->catalog()[index].id==manager_entry_id;});
        if(selected==manager_entries.end())manager_entry_id=manager_entries.empty()?"":manager_snapshot->catalog()[manager_entries.front()].id;
        const auto job=std::find_if(manager_snapshot->jobs.begin(),manager_snapshot->jobs.end(),[](const auto &j){return j.id==manager_job_id;});
        if(job==manager_snapshot->jobs.end())manager_job_id=manager_snapshot->jobs.empty()?"":manager_snapshot->jobs.front().id;
        const auto installed=std::find_if(manager_installed_entries.begin(),manager_installed_entries.end(),[](auto index){
            return manager_snapshot->installed()[index].id==manager_installed_id;
        });
        if(installed==manager_installed_entries.end())manager_installed_id=manager_installed_entries.empty()?"":
            manager_snapshot->installed()[manager_installed_entries.front()].id;
        manager_clamp_pages();
    }
    const ::Chimera::Maps::Entry *manager_entry() noexcept {
        if(manager_snapshot)for(const auto index:manager_entries)if(manager_snapshot->catalog()[index].id==manager_entry_id)return &manager_snapshot->catalog()[index];
        return nullptr;
    }
    const ::Chimera::Maps::Job *manager_job() noexcept {
        if(manager_snapshot)for(const auto &job:manager_snapshot->jobs)if(job.id==manager_job_id)return &job;
        return nullptr;
    }
    const ::Chimera::Maps::InstalledEntry *manager_installed() noexcept {
        if(manager_snapshot)for(const auto &entry:manager_snapshot->installed())if(entry.id==manager_installed_id)return &entry;
        return nullptr;
    }
    std::string manager_removal_key(const ::Chimera::Maps::InstalledEntry *entry) {
        if(manager_selected_removals.empty())return entry?entry->id:"";
        std::string key;
        for(const auto &id:manager_selected_removals){key+=id;key+='\n';}
        return key;
    }
    const char *manager_hint(int id,std::string_view language) noexcept {
        using namespace ManagerText;
        if(id==ManagerLocal)return get(LocalHelp,language);
        if(id==ManagerCatalog)return get(CatalogHelp,language);
        if(id==ManagerInstalled)return get(InstalledHelp,language);
        if(id==ManagerDownloads)return get(DownloadsHelp,language);
        if(id==ManagerSettings)return get(SettingsHelp,language);
        if(id==ManagerRefresh)return get(manager_view==ManagerUI::View::Collections?CollectionRefreshHelp:
            manager_view==ManagerUI::View::Installed?ScanHelp:RefreshHelp,language);
        if(id==ManagerCollectionsDownload)return get(CollectionHelp,language);
        if(id==ManagerCollections || manager_view==ManagerUI::View::Collections) {
            return get(manager_collection()?CollectionHelp:CollectionSelect,language);
        }
        if(id==ManagerDownload)return get(DownloadHelp,language);
        if(id==ManagerCancel)return get(CancelHelp,language);
        if(id==ManagerRetry)return get(RetryHelp,language);
        if(id==ManagerP2P)return get(P2PMasterHelp,language);
        if(id==ManagerSharing)return get(SharingToggleHelp,language);
        if(id==ManagerShareScope)return get(SharingHelp,language);
        if(id>=ManagerIdleDown && id<=ManagerMultiUp)return get(UploadHelp,language);
        if(id==ManagerShare)return get(ShareMapHelp,language);
        if(id==ManagerVerify)return get(VerifyHelp,language);
        if(id==ManagerVerifyBatch || id==ManagerStopVerifyBatch)return get(id==ManagerStopVerifyBatch?StopVerifyHelp:VerifyAllHelp,language);
        if(id==ManagerRemove)return get(RemoveHelp,language);
        if(id==ManagerPause || id==ManagerResume)return get(PauseHelp,language);
        if(id==ManagerPriority)return get(PriorityHelp,language);
        if(id==ManagerSearch)return get(SearchHelp,language);
        if(manager_row_action(id) && manager_view==ManagerUI::View::Catalog)return get(SelectionLimit,language);
        return get(manager_view==ManagerUI::View::Catalog?CatalogHelp:manager_view==ManagerUI::View::Downloads?DownloadsHelp:
            manager_view==ManagerUI::View::Settings?SettingsHelp:manager_view==ManagerUI::View::Installed?InstalledHelp:LocalHelp,language);
    }
    bool manager_collections_action(int id,std::string_view language) {
        if(id==ManagerRefresh || id==Reload) {
            std::string status;
            const bool accepted=MapManager::refresh_collections(status);
            r.status=accepted?ManagerText::get(ManagerText::RefreshRequested,language):ManagerUI::label(status);
            return true;
        }
        if(id==Save || id==Cancel)return true;
        if(id==ManagerCollectionsBack) {
            manager_collection_id.clear();
            manager_members_page=0;
            manager_collection_member.reset();
            r.controls.clear();
            return true;
        }
        if(id>=ManagerCollectionFilterBase && id<ManagerCollectionFilterBase+4 && manager_snapshot && !manager_collection()) {
            manager_collection_filter=static_cast<unsigned>(id-ManagerCollectionFilterBase);
            manager_collections_page=0;
            manager_sync_collections();
            return true;
        }
        if(!manager_snapshot)return false;
        const auto *group=manager_collection();
        auto &page=group?manager_members_page:manager_collections_page;
        const auto count=group?group->members.size():manager_collection_entries.size();
        const auto rows=ManagerUI::visible_rows(ManagerUI::View::Collections,panel_height(),group!=nullptr);
        if(id==ManagerPrevious || id==ManagerNext) {
            page=id==ManagerPrevious?ManagerUI::previous_page(page,rows):ManagerUI::next_page(page,count,rows);
            manager_collection_member.reset();
            r.controls.clear();
            return true;
        }
        if(manager_row_action(id)) {
            if(static_cast<unsigned>(id-ManagerRowBase)>=rows)return true;
            const auto index=page+static_cast<std::size_t>(id-ManagerRowBase);
            if(index>=count)return true;
            if(group)manager_collection_member=index;
            else {
                manager_collection_id=manager_snapshot->collections()[manager_collection_entries[index]].id;
                manager_members_page=0;
                manager_collection_member.reset();
                r.controls.clear();
            }
            return true;
        }
        if(id==ManagerCollectionsDownload) {
            if(!group || manager_snapshot->collections_refreshing ||
                std::none_of(group->members.begin(),group->members.end(),[](const auto &member) {
                    return member.state==MapManager::CollectionMemberState::missing;
                }))return true;
            std::string status;
            MapManager::enqueue_collection(group->id,status);
            r.status=ManagerUI::label(status);
            return true;
        }
        return false;
    }
    bool manager_action(int id,std::string_view language) {
        auto tr=[&](ManagerText::Key key){return ManagerText::get(key,language);};
        if((id>=ManagerLocal && id<=ManagerStopVerifyBatch && id!=ManagerSearch) || manager_row_action(id))manager_search_active=false;
        if(id!=ManagerRemove)manager_remove_confirmation.clear();
        if((id>=ManagerLocal && id<=ManagerSettings) || id==ManagerInstalled || id==ManagerCollections) {
            manager_search_active=false;
            manager_view=id==ManagerInstalled?ManagerUI::View::Installed:id==ManagerCollections?ManagerUI::View::Collections:
                static_cast<ManagerUI::View>(id-ManagerLocal);
            if(ManagerUI::download_view(manager_view))manager_download_view=manager_view;
            manager_sync();
            if(manager_view==ManagerUI::View::Local)content_view(true);
            r.status=manager_hint(id,language);
            if(manager_view==ManagerUI::View::Installed && (!manager_snapshot || manager_snapshot->installed().empty())) {
                std::string status;if(!::Chimera::Maps::scan_installed(status))r.status=ManagerUI::label(status);
            }
            if(manager_view==ManagerUI::View::Collections && !manager_collections_started) {
                std::string status;
                manager_collections_started=MapManager::refresh_collections(status);
                if(!manager_collections_started)r.status=ManagerUI::label(status);
            }
            r.controls.clear();clamp_panel();return true;
        }
        if(manager_view==ManagerUI::View::Local)return false;
        if(id==Compact) {
            r.compact=!r.compact;
            r.controls.clear();clamp_panel();return true;
        }
        if(manager_view==ManagerUI::View::Collections)return manager_collections_action(id,language);
        if(id==Save || id==Cancel){r.status=tr(ManagerText::SettingsHelp);return true;}
        if(id==ManagerRefresh || id==Reload) {
            // Queue progress is already live; refreshing here must not update an unrelated catalog.
            if(manager_view==ManagerUI::View::Downloads){r.status=tr(ManagerText::DownloadsHelp);return true;}
            std::string status;
            const bool accepted=manager_view==ManagerUI::View::Installed ? ::Chimera::Maps::scan_installed(status) : ::Chimera::Maps::refresh_catalog(status);
            r.status=accepted?tr(manager_view==ManagerUI::View::Installed?ManagerText::Queued:ManagerText::RefreshRequested):ManagerUI::label(status);
            return true;
        }
        if(id==ManagerFilter) {
            manager_filter=static_cast<ManagerUI::Filter>((static_cast<unsigned>(manager_filter)+1)%3);
            manager_catalog_page=0;manager_sync(true);r.controls.clear();return true;
        }
        if(id==ManagerSort) {
            manager_sort=static_cast<ManagerUI::Sort>((static_cast<unsigned>(manager_sort)+1)%3);
            manager_catalog_page=0;manager_sync(true);r.controls.clear();return true;
        }
        if(id==ManagerSearch) {
            manager_search_active=true;manager_search_select_all=true;
            r.status=tr(ManagerText::SearchHelp);return true;
        }
        if(id==ManagerClearSelection){
            (manager_view==ManagerUI::View::Installed?manager_selected_removals:manager_selected_entries).clear();
            return true;
        }
        if(id==ManagerPrevious || id==ManagerNext) {
            auto &page=manager_view==ManagerUI::View::Catalog?manager_catalog_page:manager_view==ManagerUI::View::Installed?manager_installed_page:manager_download_page;
            const auto count=manager_view==ManagerUI::View::Catalog?manager_entries.size():!manager_snapshot?0:
                manager_view==ManagerUI::View::Installed?manager_installed_entries.size():manager_snapshot->jobs.size();
            const auto rows=ManagerUI::visible_rows(manager_view,panel_height());
            page=id==ManagerPrevious?ManagerUI::previous_page(page,rows):ManagerUI::next_page(page,count,rows);
            if(manager_snapshot && page<count) {
                if(manager_view==ManagerUI::View::Catalog)manager_entry_id=manager_snapshot->catalog()[manager_entries[page]].id;
                else if(manager_view==ManagerUI::View::Installed)manager_installed_id=manager_snapshot->installed()[manager_installed_entries[page]].id;
                else manager_job_id=manager_snapshot->jobs[page].id;
            }
            r.controls.clear();return true;
        }
        if(manager_row_action(id)) {
            const auto row=static_cast<std::size_t>(id-ManagerRowBase);
            if(!manager_snapshot || row>=ManagerUI::visible_rows(manager_view,panel_height()))return true;
            if(manager_view==ManagerUI::View::Catalog && manager_catalog_page+row<manager_entries.size()) {
                const auto &entry=manager_snapshot->catalog()[manager_entries[manager_catalog_page+row]];manager_entry_id=entry.id;
                if(entry.downloadable && !entry.installed && !ManagerUI::toggle_selection(manager_selected_entries,entry.id,true))r.status=tr(ManagerText::SelectionLimit);
            }
            else if(manager_view==ManagerUI::View::Downloads && manager_download_page+row<manager_snapshot->jobs.size())
                manager_job_id=manager_snapshot->jobs[manager_download_page+row].id;
            else if(manager_view==ManagerUI::View::Installed && manager_installed_page+row<manager_installed_entries.size()) {
                const auto &entry=manager_snapshot->installed()[manager_installed_entries[manager_installed_page+row]];
                manager_installed_id=entry.id;
                if(entry.can_remove && !ManagerUI::toggle_selection(manager_selected_removals,entry.id,true))
                    r.status=tr(ManagerText::SelectionLimit);
            }
            return true;
        }
        if(id==ManagerDownload) {
            if(!manager_snapshot)return true;
            const auto requested=manager_selected_entries;std::size_t accepted=0;std::string failure;
            for(const auto &id:requested) {
                const auto entry=std::find_if(manager_snapshot->catalog().begin(),manager_snapshot->catalog().end(),[&](const auto &item){return item.id==id;});
                if(entry==manager_snapshot->catalog().end() || !entry->downloadable || entry->installed)continue;
                std::string status;
                if(::Chimera::Maps::enqueue(id,status)){++accepted;manager_selected_entries.erase(id);}else failure=ManagerUI::label(status,100);
            }
            r.status=std::string(tr(ManagerText::Queued))+" "+std::to_string(accepted)+"/"+std::to_string(requested.size())+(failure.empty()?"":" | "+failure);
            if(accepted && manager_selected_entries.empty()){manager_view=ManagerUI::View::Downloads;manager_search_active=false;}
            manager_sync(true);r.controls.clear();clamp_panel();
            return true;
        }
        if(id==ManagerCancel || id==ManagerRetry) {
            if(const auto *job=manager_job();job && (id==ManagerCancel?job->cancelable:job->retryable)) {
                std::string status;
                const bool accepted=id==ManagerCancel ? ::Chimera::Maps::cancel(job->id,status) : ::Chimera::Maps::retry(job->id,status);
                r.status=accepted?tr(id==ManagerCancel?ManagerText::Canceling:ManagerText::Queued):ManagerUI::label(status);
            }
            return true;
        }
        if(id==ManagerP2P) {
            std::string status;
            const bool next=!::Chimera::Maps::p2p_enabled();
            if(SettingsPanels::save_map_p2p_enabled(next,status) && ::Chimera::Maps::set_p2p_enabled(next,status))
                r.status=tr(::Chimera::Maps::p2p_enabled()?ManagerText::P2POn:ManagerText::P2POff);
            else r.status=ManagerUI::label(status);
            return true;
        }
        if(id==ManagerSharing) {
            std::string status;const bool next=!::Chimera::Maps::sharing_enabled();
            if(SettingsPanels::save_map_sharing_settings(MapManager::sharing_policy(),next,status) && MapManager::set_sharing_enabled(next,status))
                r.status=tr(!next?ManagerText::SharingOff:MapManager::p2p_enabled()?ManagerText::SharingOn:ManagerText::SharingPaused);
            else r.status=ManagerUI::label(status);
            return true;
        }
        if(id>=ManagerShareScope && id<=ManagerMultiUp) {
            auto policy=MapManager::sharing_policy();
            if(id==ManagerShareScope)policy.share_all=!policy.share_all;
            else {
                auto &rate=id==ManagerIdleDown || id==ManagerIdleUp?policy.idle_kib:policy.multiplayer_kib;
                rate=ManagerUI::step_upload_rate(rate,id==ManagerIdleUp || id==ManagerMultiUp);
            }
            std::string status;
            if(SettingsPanels::save_map_sharing_settings(policy,std::nullopt,status) && MapManager::set_sharing_policy(policy,status))
                r.status=tr(id==ManagerShareScope?(policy.share_all?ManagerText::ShareAll:ManagerText::ShareSelected):ManagerText::UploadHelp);
            else r.status=ManagerUI::label(status);
            return true;
        }
        if((id==ManagerVerifyBatch || id==ManagerStopVerifyBatch) && manager_view==ManagerUI::View::Installed) {
            if(!manager_snapshot)return true;
            std::string status;
            const bool stop=id==ManagerStopVerifyBatch;
            const auto accepted=stop?MapManager::cancel_verify_all(status):MapManager::verify_all_installed(status);
            if(accepted)r.status.clear();
            else r.status=ManagerUI::label(status);
            return true;
        }
        if(id==ManagerVerify || id==ManagerRemove || id==ManagerShare) {
            const auto *entry=manager_installed();if(!entry || !manager_snapshot)return true;
            std::string status;bool accepted=false;
            if(id==ManagerVerify && !entry->verifying && !manager_snapshot->verification.active()) {
                accepted=::Chimera::Maps::verify_installed(entry->id,status);
                r.status=accepted?tr(ManagerText::Verifying):ManagerUI::label(status);
            } else if(id==ManagerRemove && (!manager_selected_removals.empty() || (entry && ManagerUI::remove_control_enabled(entry->can_remove,entry->verifying)))) {
                const auto key=manager_removal_key(entry);
                if(!manager_remove_confirmation.matches(key,manager_snapshot->installed_revision)) {
                    manager_remove_confirmation.arm(key,manager_snapshot->installed_revision);r.status=tr(ManagerText::ConfirmRemoveHelp);return true;
                }
                std::vector<std::string> ids(manager_selected_removals.begin(),manager_selected_removals.end());
                if(ids.empty())ids.push_back(entry->id);
                accepted=::Chimera::Maps::remove_installed(ids,manager_snapshot->installed_revision,status);
                manager_remove_confirmation.clear();
                if(accepted)manager_selected_removals.clear();
                r.status=accepted?tr(ManagerText::Queued):ManagerUI::label(status);
            } else if(id==ManagerShare && !MapManager::sharing_policy().share_all &&
                    ManagerUI::sharing_control_enabled(entry->sharing_allowed,entry->shareable,entry->verified,entry->verifying)) {
                const bool enabled=!entry->sharing_allowed;
                accepted=::Chimera::Maps::set_map_sharing(entry->id,enabled,status);
                r.status=accepted?tr(enabled?ManagerText::ConsentOn:ManagerText::ConsentOff):ManagerUI::label(status);
            }
            return true;
        }
        if(id==ManagerPause || id==ManagerResume || id==ManagerPriority) {
            const auto *job=manager_job();if(!job)return true;
            std::string status;bool accepted=false;
            if(id==ManagerPause && job->pauseable)accepted=::Chimera::Maps::pause(job->id,status);
            else if(id==ManagerResume && job->resumable)accepted=::Chimera::Maps::resume(job->id,status);
            else if(id==ManagerPriority && !job->active && (job->pauseable || job->resumable))
                accepted=::Chimera::Maps::set_priority(job->id,ManagerUI::next_priority(job->priority),status);
            else return true;
            r.status=accepted?tr(ManagerText::Queued):ManagerUI::label(status);return true;
        }
        return false;
    }
