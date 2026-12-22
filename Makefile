NAME = ircserv

CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -pedantic-errors
CPPFLAGS = -Iinclude

CMD_DIR = src/Commands

SRCS = src/main.cpp \
       src/Server.cpp \
       src/ServerUtils.cpp \
       src/Utils.cpp \
       src/Client.cpp \
       src/Message.cpp \
       src/Channel.cpp \
       $(CMD_DIR)/PASS.cpp \
       $(CMD_DIR)/NICK.cpp \
       $(CMD_DIR)/USER.cpp \
       $(CMD_DIR)/QUIT.cpp \
       $(CMD_DIR)/registration.cpp \
       $(CMD_DIR)/reply.cpp \
       $(CMD_DIR)/JOIN.cpp \
       $(CMD_DIR)/TOPIC.cpp \
       $(CMD_DIR)/KICK.cpp \
       $(CMD_DIR)/INVITE.cpp \
       $(CMD_DIR)/PING.cpp \
       $(CMD_DIR)/PART.cpp \
       $(CMD_DIR)/PRIVMSG.cpp \
       $(CMD_DIR)/MODE.cpp

OBJS = $(SRCS:.cpp=.o)

HEADERS = include/Server.hpp \
          include/Client.hpp \
          include/Message.hpp \
          include/Channel.hpp

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

%.o: %.cpp $(HEADERS)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	$(RM) $(OBJS)

fclean: clean
	$(RM) $(NAME)

re: fclean
	$(MAKE) all

debug:
	$(MAKE) fclean
	$(MAKE) all CXXFLAGS="$(CXXFLAGS) -DDEBUG -g3"

.PHONY: all clean fclean re debug


# NAME = ircserv

# CXX = c++
# CXXFLAGS = -Wall -Wextra -Werror -std=c++98

# SRCS = 	main.cpp \
# 		Server.cpp \
# 		ServerUtils.cpp \
# 	   	Client.cpp \
# 	   	Message.cpp \
# 		Channel.cpp \
# 		Commands/PASS.cpp \
# 		Commands/NICK.cpp \
# 		Commands/USER.cpp \
# 		Commands/QUIT.cpp \
# 		Commands/registration.cpp \
# 		Commands/reply.cpp \
# 		Commands/JOIN.cpp \
# 		Commands/PING.cpp \


# OBJS = $(SRCS:.cpp=.o)

# all: $(NAME)

# $(NAME): $(OBJS)
# 	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

# %.o: %.cpp Server.hpp Client.hpp
# 	$(CXX) -I. $(CXXFLAGS) -c $< -o $@

# clean:
# 	rm -f $(OBJS)

# fclean: clean
# 	rm -f $(NAME)

# re: fclean all

# debug:
# 	$(MAKE) fclean
# 	$(MAKE) all CXXFLAGS="$(CXXFLAGS) -DDEBUG -g3"

# .PHONY: all clean fclean re debug 