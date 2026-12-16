#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <string>

class Client{
public:
    Client();
    explicit Client(int fd, const std::string& hostname);
    ~Client();

    // 情報の取得（ゲッター）
    int                getFd() const;
    // int                getId() const;
    const std::string& getHostname() const;
    const std::string& getNickname() const;
    const std::string& getUsername() const;
    const std::string& getRealname() const;
    std::string        getPrefix() const;

    bool isAuthenticated() const;
    bool isRegistered() const;

    // 情報の設定（セッター）
    void setNickname(const std::string& nick);
    void setUsername(const std::string& user);
    void setRealname(const std::string& real);
    void setAuthenticated(bool value);
    void setRegistered(bool value);

    // 送受信バッファへのアクセス
    std::string&       getRecvBuffer();
    const std::string& getRecvBuffer() const;
    std::string&       getSendBuffer();
    const std::string& getSendBuffer() const;

    bool isDisconnecting() const;
    void setDisconnecting(bool value);
    
private:
    int         _fd;
    // int         _id;
    std::string _hostname;
    std::string _nickname;
    std::string _username;
    std::string _realname;
    bool        _authenticated;
    bool        _registered;
    std::string _recvBuffer;
    std::string _sendBuffer;
    bool        _disconnecting;
};

#endif
