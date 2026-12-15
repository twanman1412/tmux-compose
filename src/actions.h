#ifndef SRC_ACTIONS_H_
#define SRC_ACTIONS_H_

/* Handle `tmux-compose --action <name> <session> <window-id>`, as invoked by the
 * tmux key bindings. argv[0] is the action name. Always reports through tmux. */
int action_run(int argc, char *argv[]);

#endif  // SRC_ACTIONS_H_
