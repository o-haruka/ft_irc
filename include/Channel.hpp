#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <cstddef> // size_t
#include <set>
#include <string>

class Channel
{
    public:
        Channel();
        explicit Channel(const std::string& name);
        ~Channel();

        // 基本情報
        const std::string&   getName() const;
        const std::string&   getTopic() const;
        void                 setTopic(const std::string& topic);

        // メンバー管理
        const std::set<int>& getMembers() const;
        bool                 hasMember(int fd) const;
        void                 addMember(int fd);
        void                 removeMember(int fd);
        bool                 isEmpty() const;
        size_t               memberCount() const;

        // オペレーター管理 (+o / -o)
        bool                 isOperator(int fd) const;
        void                 addOperator(int fd);
        void                 removeOperator(int fd);

        // 招待リスト管理 (INVITE / +i)
        bool                 isInvited(int fd) const;
        void                 addInvite(int fd);
        void                 removeInvite(int fd);

        // モード管理 (+i, +t, +k, +l)
        bool                 isInviteOnly() const;
        void                 setInviteOnly(bool value);

        bool                 isTopicRestricted() const;
        void                 setTopicRestricted(bool value);

        bool                 hasKey() const;
        const std::string&   getKey() const;
        void                 setKey(const std::string& key);
        void                 clearKey();

        bool                 hasUserLimit() const;
        size_t               getUserLimit() const;
        void                 setUserLimit(size_t limit);
        void                 clearUserLimit();

        // ------------------------------------------
        // モード適用（実際に変更が起きた場合のみ true を返す）
        // ------------------------------------------
        bool                 applyModeI(bool enable);
        bool                 applyModeT(bool enable);
        bool                 applyModeK(bool enable, const std::string& key);
        bool                 applyModeL(bool enable, size_t limit);
        bool                 applyModeO(int fd, bool enable);

        // 現在のモード文字列（例: "+it", "+kl"）
        std::string          getModeString() const;


    private:
        std::string   _name;
        std::string   _topic;
        std::set<int> _members;
        std::set<int> _operators;
        std::set<int> _invited;

        bool          _inviteOnly;      // +i
        bool          _topicRestricted; // +t
        std::string   _key;             // +k（空文字なら未設定）
        size_t        _userLimit;       // +l（0なら上限なし）
};

#endif
