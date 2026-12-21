#include "Channel.hpp"
#include <sstream>

/*
M = Members
O = Operators
I = Invited

Channelクラスの関係性について
- Operatorは必ずMemberである。
- 参加済みのMemberは招待待ちリストに存在しない。
*/

// ============================================================
// 1. Constructor / Destructor
// ============================================================


/*
初期状態：
招待制          OFF
トピック制限     OFF
人数制限        なし


privateメンバのstd::string, std::setはそれぞれの
デフォルトコンストラクタによって空の状態に初期化されるため、
初期化リストに書かなくて良い。

*/
Channel::Channel()
    : _inviteOnly(false),
      _topicRestricted(false),
      _userLimit(0)
{
}

Channel::Channel(const std::string &name)
    : _name(name),
      _inviteOnly(false),
      _topicRestricted(false),
      _userLimit(0)
{
}

Channel::~Channel()
{
}

// ============================================================
// 2. Channel Information
// ============================================================


/*
チャンネル名はコンストラクタで決定し、その後変更しない設計であるため、
setName()は存在しない。


*/
const std::string &Channel::getName() const
{
  return _name;
}

const std::string &Channel::getTopic() const
{
  return _topic;
}

// IRCのTOPICコマンドによって変更されるためsetterが必要
void Channel::setTopic(const std::string &topic)
{
  _topic = topic;
}

// ============================================================
// 3. Member Management
// ============================================================

const std::set<int> &Channel::getMembers() const
{
  return (_members);
}

bool Channel::hasMember(int fd) const
{
  return (_members.find(fd) != _members.end());
}

// チャンネルに新しいメンバを追加する
// 使用コマンド: JOIN

/*
ex) fd=6のユーザが招待されチャンネルに参加

| メンバ変数 | Before | After |
|---|---|---|
| `_members` | {4, 5} | {4, 5, 6} |
| `_operators` | {4} | {4} |
| `_invited` | {6, 7} | {7} |


*/
void Channel::addMember(int fd)
{
  _members.insert(fd);
  // 対象fdが存在しなくてもエラーにはならないのでif (isInvited(fd))の確認は不要
  _invited.erase(fd);
}

/* 
チャンネルからメンバを削除する
使用場面: PART 自主退出
       : KICK 強制退出
       : QUIT サーバから退出      
*/ 

/*
ex)オペレータであるfd4が退出
`channel.removeMember(4);`
| メンバ変数 | Before | After |
|---|---|---|
| `_members` | {4, 5, 6} | {5, 6} |
| `_operators` | {4, 5} | {5} |
| `_invited` | {7} | {7} |
*/
void Channel::removeMember(int fd)
{
  _members.erase(fd);
  _operators.erase(fd);
}


/*
チャンネルに誰もいないか確認をする
用途：　チャンネルを削除するタイミングの判断
*/
bool Channel::isEmpty() const
{
  return (_members.empty());
}

/* 
現在チャンネルに所属している人数を取得
用途： MODE +lによる人数制限の確認
*/
size_t Channel::memberCount() const
{
  return (_members.size());
}


// ============================================================
// 4. Operator Management
// 
// 操作対象：　std::set<int> _operators;
// ============================================================
/*
operatorとは？
-> チャンネル内で特別な操作を許可されたユーザ
operatorはチャンネル毎に管理される

| 操作 | 一般メンバー | Operator |
|---|---|---|
| メッセージ送信 | ○ | ○ |
| チャンネルから自主退出 | ○ | ○ |
| KICK（強制退出） | × | ○ |
| INVITE（招待制の場合） | × | ○ |
| TOPIC変更（+tの場合） | × | ○ |
| MODE変更 | × | ○ |
| 他人へのOperator権限付与 | × | ○ |


*/


/*
指定されたユーザがこのチャンネルのオペレータかどうかを確認

使用コマンド：
KICK
INVITE
TOPIC
MODE

*/


bool Channel::isOperator(int fd) const
{
  return (_operators.find(fd) != _operators.end());
}

/*
指定されたメンバにOperator権限を付与
ケース１：新規チャンネルを作成したとき
ケース２：MODE +o 

*/
void Channel::addOperator(int fd)
{
  //　参加しているメンバに入っていることを確認する
  if (hasMember(fd))
    _operators.insert(fd);
}

/*
指定されたユーザからOperator権限を剥奪
使用コマンド： MODE -o

権限は剥奪されるが、一般メンバとしてチャンネルに残る
*/
void Channel::removeOperator(int fd)
{
  _operators.erase(fd);
}


// ============================================================
// 5. Invitation Management
// 
// 対象のメンバ変数：std::set<int> _invited;
// ============================================================
  
/*
指定されたユーザが招待リストに登録されているかどうか？の確認
使用箇所：JOINコマンド

*/
bool Channel::isInvited(int fd) const
{
  return (_invited.find(fd) != _invited.end());
}

void Channel::addInvite(int fd)
{
  /*
  すでにチャンネルに参加してるユーザを招待リストに追加する必要がない。
  もしこのチェックがなけレバ、fd6が参加済みでありながら招待待ちでもある状態が作れてしまう

  */
    if (!hasMember(fd))
      _invited.insert(fd);

}

/* 
招待されたユーザを招待リストから削除する
ケース１：招待されたユーザがJOINした

ケース２：招待されたユーザが参加する前に切断した


*/
void Channel::removeInvite(int fd)
{
  _invited.erase(fd);
}


// ============================================================
// 6. Channel Modes
// ============================================================

bool Channel::isInviteOnly() const
{
	return (_inviteOnly);
}

void Channel::setInviteOnly(bool value)
{
	_inviteOnly = value;
}

bool Channel::isTopicRestricted() const
{
	return (_topicRestricted);
}

void Channel::setTopicRestricted(bool value)
{
	_topicRestricted = value;
}
bool Channel::hasKey() const
{
	return !_key.empty();
}

const std::string &Channel::getKey() const
{
	return _key;
}

void Channel::setKey(const std::string& key)
{
	_key = key;
}
void Channel::clearKey()
{
	_key.clear();
}

bool Channel::hasUserLimit() const
{
	return (_userLimit) != 0;
}

size_t Channel::getUserLimit() const
{
	return (_userLimit);
}

void Channel::setUserLimit(size_t limit)
{
	_userLimit = limit;
}
void Channel::clearUserLimit()
{
	_userLimit = 0;
}

// ============================================================
// 7. MODE
// ============================================================
bool Channel::applyModeI(bool enable)
{
	if (_inviteOnly == enable)
		return false;
	_inviteOnly = enable;
	return true;
}

bool Channel::applyModeT(bool enable)
{
	if (_topicRestricted == enable)
		return false;
	_topicRestricted = enable;
	return true;
}

bool Channel::applyModeK(bool enable, const std::string &key)
{
	if (!enable)
	{
		if (!hasKey())
			return false;
		clearKey();
		return true;
	}
	if (key.empty() || (hasKey() && _key == key))
		return false;
	setKey(key);
	return true;
}

bool Channel::applyModeL(bool enable, size_t limit)
{
	if (!enable)
	{
		if (!hasUserLimit())
			return false;
		clearUserLimit();
		return true;
	}
	if (limit == 0 || (hasUserLimit() && _userLimit == limit))
		return false;
	setUserLimit(limit);
	return true;
}

bool Channel::applyModeO(int fd, bool enable)
{
	if (enable)
	{
		if (!hasMember(fd) || isOperator(fd))
			return false;
		addOperator(fd);
		return true;
	}
	if (!isOperator(fd))
		return false;
	removeOperator(fd);
	return true;
}

// ============================================================
// 8. Mode String
// ============================================================
std::string Channel::getModeString() const {
  std::string modes = "+";
  std::string params;

  if(_inviteOnly)
      modes += "i";
  
  if(_topicRestricted)
      modes += "t";

  if(hasKey()){
      modes += "k";
      params = " " + _key;
  }

  if (hasUserLimit()) {
    std::ostringstream oss;
    oss << _userLimit;
    modes += "l";
      params += " " + oss.str();
  }

  return modes + params;
}
