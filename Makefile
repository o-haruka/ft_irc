NAME = ircserv

CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98

SRCS = 	main.cpp \
		Server.cpp \
	   	Client.cpp \
	   	Message.cpp \
		Channel.cpp \
		Commands/PASS.cpp \
		Commands/NICK.cpp \
		Commands/USER.cpp \
		Commands/PING.cpp \
		Commands/registration.cpp \
		Commands/reply.cpp \
		Commands/JOIN.cpp


OBJS = $(SRCS:.cpp=.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

%.o: %.cpp Server.hpp Client.hpp
	$(CXX) -I. $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

debug:
	$(MAKE) fclean
	$(MAKE) all CXXFLAGS="$(CXXFLAGS) -DDEBUG -g3"

.PHONY: all clean fclean re debug 