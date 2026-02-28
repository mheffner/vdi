#! /bin/sh

${AUTORECONF:-autoreconf} -i --force

if [ $? != 0 ]; then
    echo
    echo "ERROR: ${AUTORECONF:-autoreconf} failed to run. Check logs and try again."
    echo
    exit 1;
fi

if test -z "$*"; then
    echo
    echo "I am going to run ./configure with no arguments - if you wish "
    echo "to pass any to it, please specify them on the $0 command line."
    echo
fi

./configure "$@"

if [ $? = 0 ]; then
    echo
    echo "Now type 'make' to compile."
    echo
else
    echo
    echo "ERROR: Configure script failed to run -- check config.log."
    echo
    exit 1
fi
