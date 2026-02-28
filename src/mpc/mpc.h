/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 * $Id: mpc.h 3770 2005-07-11 15:59:29Z mheffner $
 */
#ifndef __MPC_H__
#define __MPC_H__

/*
 * MPC: MPI Process Communicator
 *
 * The MPICH MPD daemon is mainly used to launch jobs on a cluster,
 * however it can also be used to transfer data amongst processes on
 * the control fabric. This library intends to implement only the
 * components necessary for the communication of data amongst
 * processes.
 */

typedef struct mpc_conn *mpc_conn_t;

/********************
 * Connection setup *
 ********************/

/* mpc_create()
 *
 * Create a MPC connection. For the rank zero process, a server is
 * started and bound to the port returned in 'port'.
 *
 * Parameters:
 * rank		Rank of process
 * np		Number of processes in group
 * port		Returned port bound on
 *
 * Returns:
 *	!=NULL on success, NULL on failure.
 */
mpc_conn_t	mpc_create(int rank, int np, int *port);

/* mpc_startup()
 *
 * Start the MPC connection. For rank != 0, a connection will be made
 * to server:port, if rank == 0, these can be left unset.
 *
 * Parameters:
 * conn		MPC connection
 * server	Server hostname or IP address (rank != 0)
 * port		Server port (rank != 0)
 *
 * Returns:
 *	On success returns 0, else !=0 on failure.
 */
int		mpc_startup(mpc_conn_t conn, const char *server, int port);

/* mpc_shutdown()
 *
 * Closes the established MPC connection.
 *
 * Parameters:
 * conn		MPC connection
 */
void		mpc_shutdown(mpc_conn_t conn);

/* mpc_destroy()
 *
 * Destroys the MPC connection, deallocating any memory.
 *
 * Parameters:
 * conn		MPC connection
 */
void		mpc_destroy(mpc_conn_t conn);

/*******************
 * Query routines. *
 *******************/

/* mpc_get_rank()
 *
 * Get the rank of the MPC connection.
 *
 * Parameters:
 * conn		MPC connection
 *
 * Returns:
 *	Returns rank.
 */
int		mpc_get_rank(mpc_conn_t conn);

/* mpc_get_np()
 *
 * Get the number of processes of the MPC connection.
 *
 * Parameters:
 * conn		MPC connection
 *
 * Returns:
 *	Returns number of processes.
 */
int		mpc_get_np(mpc_conn_t conn);

/***************************
 * Communication routines. *
 ***************************/

/* mpc_scatter_all()
 *
 * Broadcast a message to all processes and gather the messages
 * broadcast from every other process. The messages are gathered into
 * the 'collect' buffer; this buffer must be 'len * np' bytes
 * long. The data at 'len * rank' of 'len' bytes will be the same as
 * the incoming message.
 *
 * Parameters:
 * conn		MPC connection
 * data		Pointer to message
 * len		Length of message in bytes
 * collect	Buffer to collect messages from all other processes
 *
 * Returns:
 * 	On success returns 0, !=0 on failure.
 */
int		mpc_scatter_all(mpc_conn_t conn, void *data, size_t len,
		    void *collect);

/* mpc_scatterv_all()
 *
 * Send a vector of messages with each component delivering to a
 * different process. The result of everyone's specific message is
 * collected in the 'collect' array. The 'len' var is the length of
 * the message, therefore, data must be 'len * np' bytes long, as well
 * as 'collect'.
 *
 * Parameters:
 * conn		MPC connection
 * data		Pointer to message vector
 * len		Length of the individual message
 * collect	Buffer to collect messages into
 *
 * Returns:
 *     	On success returns 0, != on failure.
 */
int		mpc_scatterv_all(mpc_conn_t conn, void *data, size_t len,
		    void *collect);

/* mpc_barrier()
 *
 * Perform an barrier operation amongst all processes.
 *
 * Parameters:
 * conn		MPC connection
 *
 * Returns:
 * 	On success returns 0, !=0 on failure.
 */
int		mpc_barrier(mpc_conn_t conn);


#endif /* !__MPC_H__ */
