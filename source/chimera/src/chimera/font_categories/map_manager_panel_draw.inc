// SPDX-License-Identifier: GPL-3.0-only
// Included after the established panel drawing wrappers.
    template<class Button> void draw_manager_navigation(Button &button,double inner,std::string_view language) {
        const int actions[]={ManagerLocal,manager_download_view==ManagerUI::View::Collections?ManagerCollections:ManagerCatalog,
            ManagerInstalled,ManagerDownloads,ManagerSettings};
        constexpr ManagerText::Key labels[]={ManagerText::LocalTab,ManagerText::DownloadMaps,ManagerText::InstalledTab,
            ManagerText::DownloadsTab,ManagerText::Settings};
        constexpr ManagerUI::View views[]={ManagerUI::View::Local,ManagerUI::View::Catalog,ManagerUI::View::Installed,
            ManagerUI::View::Downloads,ManagerUI::View::Settings};
        static_assert(std::size(actions)==ManagerUI::map_nav_tabs);
        for(unsigned i=0;i<ManagerUI::map_nav_tabs;++i) {
            const auto bounds=ManagerUI::map_navigation_bounds(i,inner);
            button(ManagerText::get(labels[i],language),bounds.left,bounds.top,bounds.width,actions[i],true,
                i==1?ManagerUI::download_view(manager_view):manager_view==views[i]);
        }
        if(ManagerUI::download_view(manager_view)) {
            const double half=(inner-4)/2;
            button(ManagerText::get(ManagerText::Catalog,language),8,72,half,ManagerCatalog,true,manager_view==ManagerUI::View::Catalog);
            button(ManagerText::get(ManagerText::Collections,language),12+half,72,half,ManagerCollections,true,manager_view==ManagerUI::View::Collections);
        }
    }
    std::string manager_stage_text(std::string status,std::string_view language) {
        for(auto &c:status)if(c>='A'&&c<='Z')c=static_cast<char>(c+'a'-'A');
        using namespace ManagerText;
        if(status=="queued"||status=="starting")return get(Queued,language);
        if(status=="downloading")return get(Downloading,language);
        if(status=="complete"||status=="completed")return get(Complete,language);
        if(status=="failed")return get(Failed,language);
        if(status=="canceled"||status=="cancelled")return get(Canceled,language);
        if(status=="canceling"||status=="cancelling")return get(Canceling,language);
        if(status=="verifying")return get(Verifying,language);
        if(status=="installing")return get(Installing,language);
        if(status=="paused"||status=="pausing")return get(Paused,language);
        return ManagerUI::label(status,64);
    }
    ManagerText::Key manager_collection_kind(MapManager::CollectionKind kind) noexcept {
        switch(kind) {
            case MapManager::CollectionKind::campaign:return ManagerText::CollectionCampaign;
            case MapManager::CollectionKind::firefight:return ManagerText::CollectionFirefight;
            case MapManager::CollectionKind::multiplayer:return ManagerText::CollectionMultiplayer;
        }
        return ManagerText::CollectionUnavailable;
    }
    ManagerText::Key manager_collection_state(MapManager::CollectionMemberState state) noexcept {
        switch(state) {
            case MapManager::CollectionMemberState::missing:return ManagerText::CollectionMissing;
            case MapManager::CollectionMemberState::installed:return ManagerText::CorrectVersion;
            case MapManager::CollectionMemberState::verifying:return ManagerText::Verifying;
            case MapManager::CollectionMemberState::conflict:return ManagerText::CollectionConflict;
            case MapManager::CollectionMemberState::queued:return ManagerText::Queued;
            case MapManager::CollectionMemberState::unavailable:return ManagerText::CollectionUnavailable;
        }
        return ManagerText::CollectionUnavailable;
    }
    template<class Button> void draw_manager_collections(Button &button,double x,double y,double inner,std::string_view language,
                                                            const ColorARGB &white,const ColorARGB &muted,const ColorARGB &yellow) {
        namespace M=ManagerText;
        using State=MapManager::CollectionMemberState;
        auto tr=[&](M::Key key){return M::get(key,language);};
        const auto *group=manager_collection();
        const auto layout=ManagerUI::collections_layout(panel_height(),group!=nullptr);
        const double quarter=(inner-12)/4;
        const auto count=group?group->members.size():manager_collection_entries.size();
        const auto page=group?manager_members_page:manager_collections_page;
        const bool refreshing=manager_snapshot && manager_snapshot->collections_refreshing;
        if(group) {
            button(tr(M::CollectionBack),8,48,quarter,ManagerCollectionsBack);
            button(tr(M::CollectionRefresh),12+quarter,48,quarter,ManagerRefresh,!refreshing);
            button(tr(M::Previous),16+quarter*2,48,quarter,ManagerPrevious,page>0);
            button(tr(M::Next),20+quarter*3,48,quarter,ManagerNext,ManagerUI::next_page(page,count,layout.rows)!=page);
            line(ManagerUI::label(group->title,100),x+8,y+72,inner,white);
        }else {
            constexpr M::Key kinds[]={M::All,M::CollectionCampaign,M::CollectionFirefight,M::CollectionMultiplayer};
            for(unsigned i=0;i<4;++i)
                button(M::get(kinds[i],"en"),8+i*(quarter+4),48,quarter,ManagerCollectionFilterBase+i,true,manager_collection_filter==i);
            button(tr(M::CollectionRefresh),8,72,quarter,ManagerRefresh,!refreshing);
            button(tr(M::Previous),12+quarter,72,quarter,ManagerPrevious,page>0);
            button(tr(M::Next),16+quarter*2,72,quarter,ManagerNext,ManagerUI::next_page(page,count,layout.rows)!=page);
            line(std::to_string(count),x+20+quarter*3,y+72,quarter,muted);
        }
        const double state_width=std::min(164.0,inner*.34);
        const double name_width=inner-state_width-4;
        if(group) {
            std::uint64_t missing_bytes=0;
            std::size_t missing=0,installed=0;
            for(const auto &member:group->members) {
                if(member.state==State::installed)++installed;
                if(member.state==State::missing) {++missing;missing_bytes+=member.bytes;}
            }
            char size[48];std::snprintf(size,sizeof(size),"%.1f MiB",missing_bytes/1048576.0);
            line(std::string(tr(manager_collection_kind(group->kind)))+"  |  "+std::to_string(installed)+"/"+std::to_string(count)+
                " "+tr(M::CorrectVersion)+"  |  "+tr(M::CollectionSize)+" "+size,x+8,y+94,inner,muted);
            for(unsigned row=0;row<layout.rows && page+row<count;++row) {
                const auto &member=group->members[page+row];
                const double top=layout.list_top+row*ManagerUI::row_pitch;
                auto label=std::to_string(page+row+1)+". "+ManagerUI::label(member.title.empty()?member.map_name:member.title,84);
                button(std::move(label),8,top,name_width,ManagerRowBase+row,true,manager_collection_member==page+row);
                const auto state=tr(manager_collection_state(member.state));
                const auto &color=member.state==State::conflict || member.state==State::unavailable?yellow:muted;
                line(state,x+12+name_width,y+top,state_width,color);
            }
            button(std::string(tr(M::CollectionGetMissing))+" ("+std::to_string(missing)+")",8,layout.action_top,inner,
                ManagerCollectionsDownload,missing>0 && !refreshing);
            if(!refreshing && manager_collection_member && *manager_collection_member<count) {
                const auto &member=group->members[*manager_collection_member];
                char detail[48];std::snprintf(detail,sizeof(detail),"%.1f MiB",member.bytes/1048576.0);
                line(ManagerUI::label(member.map_name+".map | "+detail),x+8,y+layout.detail_top,inner,muted);
            }
        }else {
            if(manager_snapshot)for(unsigned row=0;row<layout.rows && page+row<count;++row) {
                const auto &item=manager_snapshot->collections()[manager_collection_entries[page+row]];
                const auto top=layout.list_top+row*ManagerUI::row_pitch;
                const auto installed=std::count_if(item.members.begin(),item.members.end(),[](const auto &member){return member.state==State::installed;});
                button(ManagerUI::label(item.title,84),8,top,name_width,ManagerRowBase+row);
                line(std::string(tr(manager_collection_kind(item.kind)))+" "+std::to_string(installed)+"/"+std::to_string(item.members.size()),
                    x+12+name_width,y+top,state_width,muted);
            }
            if(!count && !refreshing) {
                const bool no_groups=!manager_snapshot || manager_snapshot->collections().empty();
                line(tr(no_groups?M::CollectionEmpty:M::CollectionNoMatches),x+8,y+layout.list_top,inner,muted);
            }
        }
        if(refreshing)line(tr(M::Verifying),x+8,y+layout.detail_top,inner,muted);
        else if(manager_snapshot && !manager_snapshot->collections_message.empty() && (!group || !manager_collection_member))
            line(ManagerUI::label(manager_snapshot->collections_message,110),x+8,y+layout.detail_top,inner,muted);
    }
    template<class Button> void draw_manager_content(Button &panel_button,double x,double y,double width,std::string_view language,
                                                     const ColorARGB &white,const ColorARGB &muted,const ColorARGB &yellow) {
        const double offset=ManagerUI::content_offset(manager_view);
        auto button=[&](std::string label,double left,double top,double control_width,int id,bool enabled=true,bool selected=false) {
            panel_button(std::move(label),left,top+offset,control_width,id,enabled,selected);
        };
        y+=offset;
        const double inner=width-16;auto tr=[&](ManagerText::Key key){return ManagerText::get(key,language);};
        if(manager_view==ManagerUI::View::Collections) {
            draw_manager_collections(button,x,y,inner,language,white,muted,yellow);
            return;
        }
        const auto height=panel_height();
        const auto operations=ManagerUI::operations_layout(height,manager_view==ManagerUI::View::Installed);
        auto search_field=[&](const std::string &query,double top) {
            Rect field{x+8,y+top,x+8+inner,y+top+18};
            panel_rect(field,{.95F,.1F,.16F,.23F});
            outline(field,manager_search_active?yellow:muted);
            panel_control(ManagerUI::label(std::string(tr(ManagerText::Search))+"  "+query+(manager_search_active?"_":"")),
                static_cast<std::int16_t>(field.left+3),static_cast<std::int16_t>(field.top),static_cast<std::int16_t>(inner-6),18,white,false);
            r.controls.push_back({field,ManagerSearch});
        };
        if(manager_view==ManagerUI::View::Settings) {
            const auto policy=MapManager::sharing_policy();
            const auto half=(inner-4)/2;
            const bool p2p=MapManager::p2p_enabled(), sharing=MapManager::sharing_enabled();
            button(tr(p2p?ManagerText::P2POn:ManagerText::P2POff),8,50,half,ManagerP2P,true,p2p);
            const auto share_label=!sharing?ManagerText::SharingOff:p2p?ManagerText::SharingOn:ManagerText::SharingPaused;
            button(tr(share_label),12+half,50,half,ManagerSharing,true,sharing && p2p);
            button(tr(policy.share_all?ManagerText::ShareAll:ManagerText::ShareSelected),8,74,inner,ManagerShareScope,true,policy.share_all);
            auto rate_row=[&](ManagerText::Key label,double top,unsigned value,int down,int up) {
                constexpr double control=32;
                const auto value_left=inner-152;
                line(tr(label),x+8,y+top,value_left-4,white);
                line(std::to_string(value)+" KiB/s",x+8+value_left,y+top,80,white);
                button("-",8+inner-2*control-4,top,control,down,value>ManagerUI::upload_rates.front());
                button("+",8+inner-control,top,control,up,value<ManagerUI::upload_rates.back());
            };
            rate_row(ManagerText::UploadIdle,100,policy.idle_kib,ManagerIdleDown,ManagerIdleUp);
            rate_row(ManagerText::UploadMulti,124,policy.multiplayer_kib,ManagerMultiDown,ManagerMultiUp);
            line(tr(ManagerText::IPNotice),x+8,y+154,inner,yellow);
            line(tr(p2p?ManagerText::SharingHelp:ManagerText::P2PMasterHelp),x+8,y+176,inner,muted);
            if(manager_snapshot)line(ManagerUI::label(manager_snapshot->message),x+8,y+198,inner,white);
            return;
        }
        if(manager_view==ManagerUI::View::Installed) {
            const auto count=manager_installed_entries.size();const auto page=manager_installed_page;
            const double quarter=(inner-12)/4;
            button(tr(ManagerText::ScanInstalled),8,48,quarter,ManagerRefresh);
            button(tr(ManagerText::Search),12+quarter,48,quarter,ManagerSearch,true,manager_search_active);
            button(tr(ManagerText::Previous),16+quarter*2,48,quarter,ManagerPrevious,page>0);
            button(tr(ManagerText::Next),20+quarter*3,48,quarter,ManagerNext,ManagerUI::next_page(page,count,operations.rows)!=page);
            search_field(manager_installed_query,72);
            if(manager_snapshot) {
                char totals[80];
                std::snprintf(totals,sizeof(totals),"%zu / %zu | %.1f MiB",count,manager_snapshot->installed().size(),
                    manager_snapshot->installed_total_bytes/1048576.0);
                line(totals,x+8,y+94,inner,muted);
            }
            for(unsigned row=0;manager_snapshot && row<operations.rows && page+row<count;++row) {
                const auto &entry=manager_snapshot->installed()[manager_installed_entries[page+row]];
                const auto state=entry.duplicate?ManagerText::Duplicate:entry.sharing_active?ManagerText::Seeding:
                    entry.verifying?ManagerText::Verifying:entry.verification_failed?ManagerText::Failed:
                    entry.verified?ManagerText::Verified:ManagerText::Unverified;
                const auto check=entry.can_remove?(manager_selected_removals.count(entry.id)?"[x] ":"[ ] "):"";
                button(check+ManagerUI::label(entry.title.empty()?entry.map_name:entry.title,80)+" | "+tr(state),8,operations.list_top+row*ManagerUI::row_pitch,inner,
                    ManagerRowBase+row,true,entry.id==manager_installed_id);
            }
            if(!count)line(tr(ManagerText::EmptyInstalled),x+8,y+operations.list_top+24,inner,muted);
            const auto *entry=manager_installed();const double half=(inner-4)/2;
            const double third=(inner-8)/3;
            const auto progress=manager_snapshot?manager_snapshot->verification:MapManager::VerificationProgress{};
            const bool allow_share=entry && !MapManager::sharing_policy().share_all &&
                ManagerUI::sharing_control_enabled(entry->sharing_allowed,entry->shareable,entry->verified,entry->verifying);
            button(tr(ManagerText::Verify),8,operations.primary_top,third,ManagerVerify,entry && !entry->verifying && !progress.active());
            button(tr(progress.active()?ManagerText::StopVerify:ManagerText::VerifyAll),12+third,operations.primary_top,third,
                progress.active()?ManagerStopVerifyBatch:ManagerVerifyBatch,manager_snapshot!=nullptr,progress.active());
            button(tr(entry && entry->sharing_allowed?ManagerText::ConsentOn:ManagerText::ConsentOff),16+third*2,operations.primary_top,third,ManagerShare,allow_share,entry && entry->sharing_allowed);
            const auto group=manager_selected_removals.size();
            const bool can_remove=group || (entry && ManagerUI::remove_control_enabled(entry->can_remove,entry->verifying));
            const bool confirming=manager_snapshot && manager_remove_confirmation.matches(manager_removal_key(entry),manager_snapshot->installed_revision);
            button(std::string(tr(confirming?ManagerText::ConfirmRemove:ManagerText::Remove))+
                   (group?" ("+std::to_string(group)+")":""),8,operations.secondary_top,half,ManagerRemove,can_remove,confirming);
            button(tr(ManagerText::ClearSelection),12+half,operations.secondary_top,half,ManagerClearSelection,group!=0);
            if(entry) {
                char details[64];
                if(entry->checksum)std::snprintf(details,sizeof(details),"%.1f MiB | CRC %08lX",entry->bytes/1048576.0,
                    static_cast<unsigned long>(*entry->checksum));
                else std::snprintf(details,sizeof(details),"%.1f MiB",entry->bytes/1048576.0);
                line(ManagerUI::label(entry->kind+" | "+details),x+8,y+operations.detail_top,inner,white);
                line(ManagerUI::label(entry->status),x+8,y+operations.counters_top,inner,entry->verified?muted:yellow);
            }
            using Stage=MapManager::VerificationStage;
            if(confirming)line(tr(ManagerText::ConfirmRemoveHelp),x+8,y+operations.error_top,inner,yellow);
            else if(progress.stage==Stage::scanning)line(tr(ManagerText::VerifyScan),x+8,y+operations.error_top,inner,muted);
            else if(progress.stage!=Stage::idle) {
                const auto state=progress.active()?ManagerText::Verifying:
                    progress.stage==Stage::canceled?ManagerText::Canceled:ManagerText::Complete;
                const auto summary=std::string(tr(state))+" "+std::to_string(progress.processed)+"/"+std::to_string(progress.total)+
                    " | "+tr(ManagerText::VerifyIssues)+" "+std::to_string(progress.failed)+
                    " | "+tr(ManagerText::VerifySkipped)+" "+std::to_string(progress.skipped);
                line(summary,x+8,y+operations.error_top,inner,progress.failed?yellow:muted);
            } else if(entry)line(tr(ManagerText::SharingPrerequisites),x+8,y+operations.error_top,inner,muted);
            return;
        }
        const bool catalog=manager_view==ManagerUI::View::Catalog;
        const auto catalog_layout=ManagerUI::catalog_layout(height);
        const auto rows=catalog?catalog_layout.rows:operations.rows;
        const double list_top=catalog?catalog_layout.list_top:operations.list_top,action_top=catalog?catalog_layout.action_top:operations.primary_top;
        const double detail_top=catalog?catalog_layout.detail_top:operations.detail_top,summary_top=catalog?catalog_layout.summary_top:operations.error_top;
        const auto count=catalog?manager_entries.size():manager_snapshot?manager_snapshot->jobs.size():0;
        const auto page=catalog?manager_catalog_page:manager_download_page;
        const double quarter=(inner-12)/4;
        if(catalog)button(tr(ManagerText::RefreshCatalog),8,48,quarter,ManagerRefresh);
        if(catalog)button(ManagerText::get(manager_filter==ManagerUI::Filter::All?ManagerText::All:manager_filter==ManagerUI::Filter::Installed?
                            ManagerText::Installed:ManagerText::Available,"en"),12+quarter,48,quarter,ManagerFilter);
        else line(tr(ManagerText::DownloadsTab),x+8,y+50,(inner-4)/2,muted);
        if(catalog) {
            button(tr(manager_sort==ManagerUI::Sort::Name?ManagerText::NameSort:manager_sort==ManagerUI::Sort::SizeAscending?
                ManagerText::SizeSort:ManagerText::SizeDescending),16+quarter*2,48,quarter,ManagerSort);
            button(tr(ManagerText::Search),20+quarter*3,48,quarter,ManagerSearch,true,manager_search_active);
            button(tr(ManagerText::Previous),8,72,quarter,ManagerPrevious,page>0);
            button(tr(ManagerText::Next),12+quarter,72,quarter,ManagerNext,ManagerUI::next_page(page,count,rows)!=page);
            button(tr(ManagerText::ClearSelection),16+quarter*2,72,quarter,ManagerClearSelection,!manager_selected_entries.empty());
            line(std::to_string(manager_selected_entries.size())+"/"+std::to_string(ManagerUI::selection_limit),x+20+quarter*3,y+74,quarter,muted);
            search_field(manager_query,96);
        }else {
            button(tr(ManagerText::Previous),16+quarter*2,48,quarter,ManagerPrevious,page>0);
            button(tr(ManagerText::Next),20+quarter*3,48,quarter,ManagerNext,ManagerUI::next_page(page,count,rows)!=page);
        }
        line(std::to_string(count)+" | "+(manager_snapshot?ManagerUI::label(manager_snapshot->message,120):std::string()),x+8,y+(catalog?120:72),inner,muted);
        for(unsigned row=0;manager_snapshot && row<rows && page+row<count;++row) {
            std::string text;bool selected=false;
            if(catalog) {
                const auto &entry=manager_snapshot->catalog()[manager_entries[page+row]];
                text=ManagerUI::label(entry.title.empty()?entry.map_name:entry.title,90);
                if(entry.downloadable && !entry.installed)text=(manager_selected_entries.count(entry.id)?"[x] ":"[ ] ")+text;
                if(entry.installed)text+=" ["+std::string(tr(ManagerText::Installed))+"]";
                selected=entry.id==manager_entry_id;
            }else {
                const auto &job=manager_snapshot->jobs[page+row];
                text=ManagerUI::label(job.title,72)+" | "+manager_stage_text(job.status,language);selected=job.id==manager_job_id;
            }
            button(std::move(text),8,list_top+row*ManagerUI::row_pitch,inner,ManagerRowBase+row,true,selected);
        }
        if(!count)line(tr(catalog?ManagerText::EmptyCatalog:ManagerText::EmptyDownloads),x+8,y+list_top+24,inner,muted);
        if(catalog) {
            const auto *entry=manager_entry();
            button(std::string(tr(ManagerText::Download))+" ("+std::to_string(manager_selected_entries.size())+")",8,action_top,inner,ManagerDownload,!manager_selected_entries.empty());
            if(entry) {
                char size[64];std::snprintf(size,sizeof(size),"%.1f MiB",entry->bytes/1048576.0);
                line(ManagerUI::label(entry->map_name+" | "+entry->source+" | "+(entry->bytes?size:tr(ManagerText::UnknownSize))),x+8,y+detail_top,inner,white);
                line(ManagerUI::label(entry->summary),x+8,y+summary_top,inner,muted);
            }else line(tr(ManagerText::SelectEntry),x+8,y+detail_top,inner,muted);
        }else {
            const auto *job=manager_job();const double half=(inner-4)/2;
            button(tr(ManagerText::Cancel),8,operations.primary_top,half,ManagerCancel,job && job->cancelable);
            button(tr(ManagerText::Retry),12+half,operations.primary_top,half,ManagerRetry,job && job->retryable);
            const double third=(inner-8)/3;
            button(tr(ManagerText::Pause),8,operations.secondary_top,third,ManagerPause,job && job->pauseable);
            button(tr(ManagerText::Resume),12+third,operations.secondary_top,third,ManagerResume,job && job->resumable);
            const auto priority=job?std::clamp(job->priority,0,2):1;
            button(tr(priority==0?ManagerText::PriorityLow:priority==1?ManagerText::PriorityNormal:ManagerText::PriorityHigh),16+third*2,
                operations.secondary_top,third,ManagerPriority,job && !job->active && (job->pauseable || job->resumable));
            if(job) {
                std::string progress;
                if(job->total)progress=std::to_string(static_cast<unsigned>(100.0*std::min(job->downloaded,job->total)/job->total))+"% | ";
                progress+="DL "+std::to_string(job->downloaded/1024)+" / "+(job->total?std::to_string(job->total/1024):"?")+" KiB | UL "+std::to_string(job->uploaded/1024)+" KiB";
                line(progress+" | "+manager_stage_text(job->status,language),x+8,y+operations.detail_top,inner,white);
                auto counters="DL "+std::to_string(job->download_speed/1024)+" / UL "+std::to_string(job->upload_speed/1024)+" KiB/s | "+
                    tr(ManagerText::Peers)+" "+std::to_string(job->peers)+" | "+tr(ManagerText::Seeds)+" "+std::to_string(job->seeds);
                if(job->active && job->download_speed && job->total>job->downloaded) {
                    const auto remaining=job->total-job->downloaded;
                    const auto seconds=(remaining-1)/job->download_speed+1;
                    if(seconds<360000) {
                        char eta[32];std::snprintf(eta,sizeof(eta)," | ~%02llu:%02llu:%02llu",
                            static_cast<unsigned long long>(seconds/3600),static_cast<unsigned long long>(seconds/60%60),
                            static_cast<unsigned long long>(seconds%60));
                        counters+=eta;
                    }
                }
                line(counters,x+8,y+operations.counters_top,inner,muted);
                line(ManagerUI::label(job->error),x+8,y+operations.error_top,inner,job->error.empty()?muted:yellow);
            }
        }
    }
