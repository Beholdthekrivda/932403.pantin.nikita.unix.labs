#include <linux/module.h>
#include <linux/blkdev.h>
#include <linux/bio.h>
#include <linux/highmem.h>

#define DEV_NAME "zero_blk"

static int major;
static struct gendisk *disk;

static void zb_submit_bio(struct bio *bio)
{
	struct bio_vec bvec;
	struct bvec_iter iter;

	if (bio_data_dir(bio) != READ) 
	{
		bio_io_error(bio);
		return;
	}

	bio_for_each_segment(bvec, bio, iter); 
	memzero_page(bvec.bv_page, bvec.bv_offset, bvec.bv_len);

	bio_endio(bio);
}

static const struct block_device_operations zb_fops = 
{
	.owner = THIS_MODULE,
	.submit_bio = zb_submit_bio,
};

static int __init zb_init(void)
{
	struct queue_limits lim = { .logical_block_size = 512 };
	int ret;

	major = register_blkdev(0, DEV_NAME);
	if (major < 0) return major;

	disk = blk_alloc_disk(&lim, NUMA_NO_NODE);
	if (IS_ERR(disk)) 
	{
		unregister_blkdev(major, DEV_NAME);
		return PTR_ERR(disk);
	}

	disk->major = major;
	disk->first_minor = 0;
	disk->minors = 1;
	disk->flags |= GENHD_FL_NO_PART;
	disk->fops = &zb_fops;
	snprintf(disk->disk_name, DISK_NAME_LEN, DEV_NAME);

	set_capacity(disk, 1024 * 1024 * 2);
	set_disk_ro(disk, true);

	ret = add_disk(disk);
	if (ret) 
	{
		put_disk(disk);
		unregister_blkdev(major, DEV_NAME);
	}
	return ret;
}

static void __exit zb_exit(void)
{
	del_gendisk(disk);
	put_disk(disk);
	unregister_blkdev(major, DEV_NAME);
}

module_init(zb_init);
module_exit(zb_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Init emulating /dev/zero");
