/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: mvarun.c 4441 2005-09-15 19:54:48Z mheffner $");

#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>

#include "uck_ioutils.h"

#define MAX_HOST_LEN 256
#define SMPI_MAX_NUMLOCALNODES 4
#define DEFAULT_ADDR_LEN 8
#define HOSTNAME_LEN 32

struct job {
	int	 pid;
};

struct job_proc {
	int	 s;

	int	 addrlen;
};

static void	usage(void);
static int	read_env_int(const char *key, int fail);
static int	jobexec(char **av, char **env, struct job *j);
static int	*create_rank_lid_table(char *alladdrs, int rank, int nprocs);

extern char **environ;
static struct job *job;

void sighand(int sig)
{

	kill(job->pid, sig);
}

int main(int ac, char **av)
{
	int rank, np;
	int s, port;
	int i;
	char *cp;
	char buf[256];
	struct sockaddr_in sin;
	struct job_proc *plist;
	socklen_t sin_len;
	char *alladdrs;
	int status;

	if (ac < 2)
		usage();

	np = read_env_int("MPIRUN_NPROCS", 1);
	rank = read_env_int("MPIRUN_RANK", 1);

	if (rank != 0) {
		fprintf(stderr, "This program should only be run on rank 0\n");
		exit(EXIT_FAILURE);
	}

	plist = (struct job_proc *)malloc(sizeof(struct job_proc) * np);
	if (plist == NULL) {
		fprintf(stderr, "Failed to malloc\n");
		exit(EXIT_FAILURE);
	}

	s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (s < 0) {
		perror("socket");
		exit(EXIT_FAILURE);
	}

	sin.sin_addr.s_addr = INADDR_ANY;
	sin.sin_port = 0;
	if (bind(s, (struct sockaddr *)&sin, sizeof(sin)) < 0) {
		perror("bind");
		exit(1);
	}

	sin_len = sizeof(sin);
	if (getsockname(s, (struct sockaddr *)&sin, &sin_len) < 0) {
		perror("getsockname");
		exit(1);
	}
  
	port =  (int)ntohs(sin.sin_port);
	listen(s, 2 * np);

	printf("Server port: %d cdi_listen_port\n", port);
	fflush(stdout);

	snprintf(buf, sizeof(buf), "MPIRUN_PORT=%d", port);
	putenv(buf);

	/* Execute job with arguments. */

	job = (struct job *)malloc(sizeof(struct job));
	if (job == NULL) {
		fprintf(stderr, "Failed to allocate memory\n");
		exit(EXIT_FAILURE);
	}

	if (jobexec(av + 1, environ, job) != 0) {
		fprintf(stderr, "Failed to execute job\n");
		exit(EXIT_FAILURE);
	}

	printf("accepting incoming connections\n");
	fflush(stdout);

	/* accept incoming connections...*/
	for (i = 0; i < np; i++) {
		int lrank, sock;

		sock = accept(s, NULL, NULL);
		if (s < 0) {
			fprintf(stderr, "Failed to accept connection\n");
			exit(EXIT_FAILURE);
		}

		uck_readn(sock, &lrank, sizeof(lrank));

		printf("got connection from rank %d \n", lrank);
		fflush(stdout);

		plist[lrank].s = sock;

		uck_readn(sock, &plist[lrank].addrlen,
		    sizeof(plist[lrank].addrlen));

		if (i == 0) {
			alladdrs = (char *)malloc(plist[lrank].addrlen * np);

			if (alladdrs == NULL) {
				fprintf(stderr,
				    "Couldn't allocated %d bytes for addrs\n",
				    plist[lrank].addrlen);
				exit(EXIT_FAILURE);
			}
		}

		uck_readn(sock, alladdrs + rank * plist[lrank].addrlen,
		    plist[lrank].addrlen);

		printf("read %*.*s from rank %d\n", plist[lrank].addrlen,
		    plist[lrank].addrlen,
		    alladdrs + rank * plist[lrank].addrlen,
		    lrank);
	}

	printf("read all local tables...calculating invidual tables..\n");
	fflush(stdout);

	for (i = 0; i < np; i++) {
		int *local_table;

		local_table = create_rank_lid_table(alladdrs, i, np);
		uck_writen(plist[i].s, local_table,
		    ((3 * sizeof(int) * np) + 2 * sizeof(int) +
			SMPI_MAX_NUMLOCALNODES * sizeof(int)));
		free(local_table);
	}

	printf("sent all local rank tables...exiting\n");
	fflush(stdout);

	for (i = 0; i < np; i++) {
		int barrier = 0;

		uck_writen(plist[i].s, &barrier, sizeof(barrier));
		close(plist[i].s);
	}

	/* handle signals */
	signal(SIGHUP, sighand);
	signal(SIGINT, sighand);
	signal(SIGPIPE, sighand);
	signal(SIGALRM, sighand);
	signal(SIGTERM, sighand);

	waitpid(job->pid, &status, 0);

	/* turn off handling */
	signal(SIGHUP, SIG_DFL);
	signal(SIGINT, SIG_DFL);
	signal(SIGPIPE, SIG_DFL);
	signal(SIGALRM, SIG_DFL);
	signal(SIGTERM, SIG_DFL);

	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	else if (WIFSIGNALED(status)) {
		kill(getpid(), WTERMSIG(status));
		return 1;
	} else
		return 0;
}

static void
usage(void)
{

	fprintf(stderr, "Usage:\tmvarun <exec> arg1 arg2 ...\n");
	exit(EXIT_FAILURE);
}

static int
read_env_int(const char *key, int fail)
{
	char *cp;

	/* Read NP */
	cp = getenv(key);
	if (cp == NULL) {
		if (fail) {
			fprintf(stderr, "Can't determine key (%s)\n", key);
			exit(EXIT_FAILURE);
		} else
			return -1;
	}

	return atoi(cp);
}

static int
jobexec(char **av, char **env, struct job *j)
{

	j->pid = fork();
	if (j->pid == -1) {
		fprintf(stderr, "Failed to fork process");
		return 1;
	}
	if (j->pid == 0) {
		signal (SIGINT, SIG_DFL);
		signal (SIGQUIT, SIG_DFL);
		signal (SIGTSTP, SIG_DFL);
		signal (SIGTTIN, SIG_DFL);
		signal (SIGTTOU, SIG_DFL);
		signal (SIGCHLD, SIG_DFL);

		if (execve(av[0], av, env) == -1)
			perror("can't run execve");
		_exit(1);
	}

	return 0;
}

/*
  Srinidhi: This function was borrowed from pmgr_mpirun_rsh.c written at OSU by Prof. Panda's group
 
  We create the viadev_addr_tb directly here and send it over to the individual processes
  If we don't do this, alladdrs is O(n^2) in space complexity, which means on a large cluster (>500 nodes)
  there are serious scalability problems. Instead of sending O(n^2) data, we now send only O(n) data,
  which is way faster
  
  changed by weihang, add hostname for SMP, length of hostname is HOSTNAME_LEN, defined in this file
  format of alladdrs: <lid0><qp1><qp2><qp3><hostname0><lid1><qp0><qp2><qp3><hostname1>...

* eg. 00000004000327840003278500032786"  ...   c0"00000005000327840003278500032786"  ...   c1"....
* rank 0: hca_lid: 00000004, qp_to rank 1: 00032784, qp to rank 2: 32785...,hostname "c0"
* rank 1: hca_lid: 00000005, qp_to rank 0: 00032784, qp to rank 2: 32785...,hostname "c1"
* I am keeping the width of all fields as 8 . For LIDs this can be reduced.
* Moreover every process need not know the QP number created for other 
* processes. But pmgr shud be modified to handle that. Keeping it simple
* for now. So QP numbers are open knowledge to all :)
*/

static int *
create_rank_lid_table(char *alladdrs, int rank, int nprocs)
{
	int i,j;
	char temp[DEFAULT_ADDR_LEN+1];
	char **hostnames_j;  
	int *local_table, *local_nodes, *l2g_rank;
	int num_local_nodes, my_local_id;
    
	hostnames_j = (char * *) malloc ( nprocs * sizeof (char *));
	for (j=0; j<nprocs; j++) 
		hostnames_j[j] = (char *) malloc (HOSTNAME_LEN * sizeof (char));
  
	/* We need the factor of 2 to store index 0 and index
	   1. local__table is a a linearized version of
	   viadev_addr_tb. We also store SMP information for smpi.
	   processing on the other end, which takes another factor of
	   2
	*/
	local_table = (int *) malloc((nprocs * 3 * sizeof(int)) + 2*sizeof(int) 
	    + SMPI_MAX_NUMLOCALNODES * sizeof(int));
	if (local_table == NULL)
		{
			printf("Unable to allocate memory to recreate QP matrix. Abortiing ...\n");
			exit(1);
		}
	bzero(local_table, (nprocs * 3 * sizeof(int)) + 2*sizeof(int) + SMPI_MAX_NUMLOCALNODES*sizeof(int));
  
	local_nodes = (int *) malloc(nprocs*sizeof(int));
	l2g_rank = (int *) malloc(SMPI_MAX_NUMLOCALNODES*sizeof(int));

	if (local_nodes == NULL || l2g_rank == NULL)
		{
			printf("Unable to allocate temporary memory to process SMP/QP matrix. Aborting ...\n");
			exit(1);
		}
  
	bzero(local_nodes, nprocs*sizeof(int));
	bzero(l2g_rank, SMPI_MAX_NUMLOCALNODES*sizeof(int));
  
	for (i=0; i< nprocs; i++ ) 
		{
			bzero(temp, DEFAULT_ADDR_LEN+1);
			strncpy(temp, alladdrs+i*(DEFAULT_ADDR_LEN*nprocs+HOSTNAME_LEN), DEFAULT_ADDR_LEN);
    
			*(local_table + (i*2) + 0) = atoi(temp);
			*(local_table + (i*2) + 1) = 0;
    
			strncpy(hostnames_j[i], alladdrs+i*(DEFAULT_ADDR_LEN*nprocs+HOSTNAME_LEN)+ DEFAULT_ADDR_LEN*nprocs, HOSTNAME_LEN);
    
			if (i == rank ) continue;
    
			if(rank < i)
				strncpy(temp, alladdrs+i*(DEFAULT_ADDR_LEN*nprocs+HOSTNAME_LEN)+(1+rank)*DEFAULT_ADDR_LEN, DEFAULT_ADDR_LEN);
			else
				strncpy(temp, alladdrs+i*(DEFAULT_ADDR_LEN*nprocs+HOSTNAME_LEN)+rank*DEFAULT_ADDR_LEN, DEFAULT_ADDR_LEN);
    
			*(local_table + (i*2) + 1) = atoi(temp);
		}
  
	num_local_nodes = 0;
	my_local_id = 0;
	for (j = 0; j < nprocs; j++)
		{
			if (strcmp ( hostnames_j[rank], hostnames_j[j]) == 0)   
				{
					if (j == rank)
						{
							my_local_id = num_local_nodes;
						}
					local_nodes[j] = num_local_nodes;
					l2g_rank[num_local_nodes]=j;
					num_local_nodes++;
				}
			else  
				{
					local_nodes[j] = -1;
				}
		}

	// printf("Rank %d: Local nodes %d\n", rank, num_local_nodes);
  
	/* We append the SMP information for all the application instances. If the instances have SMP
	   defined, they will process this information, else they will ignore it.
	   While this scheme is somewhat wasteful in space, it ensures consistency between SMP and non-SMP
	   implementations */
	*(local_table + (2*nprocs)) = num_local_nodes;
	*(local_table + (2*nprocs) + 1) = my_local_id;
	memcpy((void *)((int *)local_table + (2*nprocs) + 2), (void *)local_nodes, sizeof(int)*nprocs);
	memcpy((void *)((int *)local_table + (3*nprocs) + 2), (void *)l2g_rank, SMPI_MAX_NUMLOCALNODES*sizeof(int));
    
	for (j=0; j<nprocs; j++)  
		free(hostnames_j[j]);
  
	free(hostnames_j);  
	free(local_nodes);
	free(l2g_rank);
  
	return((int *)local_table);
}
