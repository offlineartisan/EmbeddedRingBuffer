/* Changelog ------------------------------------------------------------------
 *  06/06/2021     Initial version
 * ---------------------------------------------------------------------------*/

#ifndef RINGBUFFER_H
#define RINGBUFFER_H

#include "Block.h"

#include <string.h>

/**
 * @brief            A ring buffer is a FIFO structure that can be used to
 *                     spool data between devices.
 *
 *                     There is a Skip() function that allows the client to
 *                     control when the read cursor is changed. This is so the
 *                     client can perform an action after Read() without the
 *                     write cursor overwriting data while the read block is used.
 *
 *                     For e.g with the sequence of events:
 *                         1.    Read(1000, false)
 *                         2.    Busy writing to sd card for 5 seconds
 *                         3.    Skip()
 *
 *                     Because the skip isn't called until the writing
 *                     has finished, another thread can .Append() without
 *                     corrupting the data being written.
 *
 *
 * @attention        The ring buffer can only contain Length-1 number of entries,
 *                   because the last index is reserved for overrun checks.
 *
 * @tparam Length    The length of the backing store array.
 * @tparam T         The type of data stored.
 */
template<unsigned int LENGTH, class T>
class RingBuffer
{
public:
    RingBuffer() : read_position(0), write_position(0)
    {
    }

    ~RingBuffer()
    {
    }

    /**
     * @brief     Appends a value the end of the
     *            buffer.
     */
    void Append(T value)
    {
        /*
         * Snapshot write_position once and wrap without integer division.
         * If the next position is where the read cursor is, the buffer is full.
         */
        const unsigned int wp = write_position;
        unsigned int next_wp  = wp + 1U;
        if ((LENGTH & (LENGTH - 1U)) == 0U)
        {
            next_wp &= (LENGTH - 1U);
        }
        else if (next_wp == LENGTH)
        {
            next_wp = 0U;
        }

        if (next_wp == read_position)
        {
            /*
             * Tried to append a value while the buffer is full.
             */
            overrun_flag = true;
        }
        else
        {
            /*
             * Buffer isn't full yet, write to the curr write position
             * and increment it by 1.
             */
            overrun_flag   = false;
            data[wp]       = value;
            write_position = next_wp;
        }
    }

    /**
     * @brief                        Retrieve a continuous block of
     *                               valid buffered data.
     * @param num_reads_requested    How many reads are required.
     * @return                       A block of items containing the maximum
     *                               number the buffer can provide at this time.
     */
    Block<T> Read(unsigned int num_reads_requested)
    {
        /*
         * Snapshot both cursors once so the contiguous span calculation
         * is consistent and avoids redundant volatile loads.
         */
        const unsigned int rp         = read_position;
        const unsigned int wp         = write_position;
        const unsigned int contiguous = (rp > wp) ? (LENGTH - rp) : (wp - rp);

        Block<T> block;
        block.SetStart(&(data[rp]));
        if (num_reads_requested <= contiguous)
        {
            block.SetLength(num_reads_requested);
            return block;
        }
        block.SetLength(contiguous);
        return block;
    }

    /**
     * @brief    Advances the read position.
     *
     */
    void Skip(unsigned int num_reads)
    {
        const unsigned int rp = read_position;
        if ((LENGTH & (LENGTH - 1U)) == 0U)
        {
            read_position = (rp + num_reads) & (LENGTH - 1U);
        }
        else if (num_reads < LENGTH)
        {
            const unsigned int rem = LENGTH - rp;
            read_position =
                    (num_reads >= rem) ? (num_reads - rem) : (rp + num_reads);
        }
        else
        {
            read_position = (rp + num_reads) % LENGTH;
        }
    }

    bool Overrun()
    {
        return overrun_flag;
    }

    /**
     * @brief    The total size of the ring buffer including the full position.
     *
     */
    unsigned int Length()
    {
        return LENGTH;
    }

    /**
     * @brief    Returns the number of reads available.
     *
     */
    unsigned int Available()
    {
        const unsigned int rp = read_position;
        const unsigned int wp = write_position;
        return (rp > wp) ? ((LENGTH - rp) + wp) : (wp - rp);
    }

private:
    volatile unsigned int read_position;
    volatile unsigned int write_position;

    T data[LENGTH];

    bool overrun_flag;
};

#endif