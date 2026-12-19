#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>
#include <linux/highmem.h>

#define bd_name "lab"
#define num_sectors (1024 * 1024 * 2)

static int major;
static struct blk_mq_tag_set tag_set;
static struct gendisk *gd;

static blk_status_t request_handler(struct blk_mq_hw_ctx *hctx, const struct blk_mq_queue_data *bd)
{
    struct request *rq = bd->rq;
    blk_mq_start_request(rq);

    if (rq_data_dir(rq) != READ) {
        blk_mq_end_request(rq, BLK_STS_NOTSUPP);
        return BLK_STS_OK;
    }

    struct bio *bio;
    __rq_for_each_bio(bio, rq) {
        struct bio_vec bvec;
        struct bvec_iter iter;

        bio_for_each_segment(bvec, bio, iter) {
            void *p = kmap_local_page(bvec.bv_page);
            memset(p + bvec.bv_offset, 0, bvec.bv_len);
            kunmap_local(p);
        }
    }

    blk_mq_end_request(rq, BLK_STS_OK);
    return BLK_STS_OK;
}

static const struct blk_mq_ops mq_ops = {
    .queue_rq = request_handler,
};

static const struct block_device_operations bd_ops = {
    .owner = THIS_MODULE,
};

static int __init zero_init(void)
{
    major = register_blkdev(0, bd_name);
    if (major < 0)
        return major;

    tag_set.ops = &mq_ops;
    tag_set.nr_hw_queues = 1;
    tag_set.queue_depth = 128;
    tag_set.numa_node = NUMA_NO_NODE;

    int code;
    code = blk_mq_alloc_tag_set(&tag_set);
    if (code)
        goto err_major;

    gd = blk_mq_alloc_disk(&tag_set, NULL);
    if (IS_ERR(gd)) {
        code = PTR_ERR(gd);
        goto err_tag;
    }

    gd->major = major;
    gd->first_minor = 0;
    gd->minors = 1;
    gd->fops = &bd_ops;

    strscpy(gd->disk_name, bd_name, DISK_NAME_LEN);
    set_capacity(gd, num_sectors);
    set_disk_ro(gd, true);

    code = add_disk(gd);
    if (code)
        goto err_disk;

    pr_info("registered major=%d\n", major);
    return 0;

err_disk:
    put_disk(gd);
err_tag:
    blk_mq_free_tag_set(&tag_set);
err_major:
    unregister_blkdev(major, bd_name);
    return code;
}

static void __exit zero_exit(void)
{
    del_gendisk(gd);
    put_disk(gd);
    blk_mq_free_tag_set(&tag_set);
    unregister_blkdev(major, bd_name);
}

module_init(zero_init);
module_exit(zero_exit);
MODULE_LICENSE("GPL");