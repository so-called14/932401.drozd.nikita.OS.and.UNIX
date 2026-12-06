#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/printk.h>
#include <linux/init.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <linux/delay.h>
#include <linux/random.h>

#define number_of_works 5

struct lab_work {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
	unsigned int completed;
};

static struct workqueue_struct *queue;
static struct lab_work *works[number_of_works];

static void lab_work_handler(struct work_struct *work)
{
	struct lab_work *item;
	unsigned int stage;
	item = container_of(work, struct lab_work, work);
	pr_info("work %u started\n", item->id);

	for (stage = 0; stage < item->stages; ++stage) {
		pr_info("work %u: stage %u/%u\n", item->id, stage + 1, item->stages);
		msleep(1000);
		item->completed = stage + 1;
	}

	pr_info("work %u finished (%u/%u)\n", item->id, item->completed, item->stages);
}

static int __init tsulab_init(void)
{
	pr_info("init\n");

	queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, 2);
	if (!queue) {
		pr_err("failed to create queue\n");
		return -ENOMEM;
	}

	unsigned int i;
	int code = 0;
	for (i = 0; i < number_of_works; ++i) {
		unsigned int stages;
		stages = 4 + get_random_u32_between(4, 7 + 1);

		struct lab_work *item;
		item = kmalloc(sizeof(*item), GFP_KERNEL);
		if (!item) {
			code = -ENOMEM;
			break;
		}

		item->id = i;
		item->stages = stages;
		item->completed = 0;

		INIT_WORK(&item->work, lab_work_handler);
		works[i] = item;
		queue_work(queue, &item->work);
	}

	if (code) {
		unsigned int j;
		for (j = number_of_works; j-- > 0; )
			if (works[j])
				cancel_work_sync(&works[j]->work);

		destroy_workqueue(queue);

		for (j = 0; j < i; ++j) {
			kfree(works[j]);
		}

		pr_err("init failed, cleanup\n");
		return code;
	}

	pr_info("init done, %u works queued\n", number_of_works);
	return 0;
}

static void __exit tsulab_exit(void)
{
	pr_info("exit\n");

	unsigned int j;
	for (j = number_of_works; j-- > 0; )
		if (works[j])
			cancel_work_sync(&works[j]->work);

	destroy_workqueue(queue);

	for (j = 0; j < number_of_works; ++j) {
		if (works[j]->completed == works[j]->stages)
			pr_info("work %u completed (%u/%u)\n", works[j]->id, works[j]->completed, works[j]->stages);
		
		else
			pr_info("work %u cancelled (%u/%u)\n", works[j]->id, works[j]->completed, works[j]->stages);

		kfree(works[j]);
	}

	pr_info("exit done\n");
}

module_init(tsulab_init);
module_exit(tsulab_exit);
MODULE_LICENSE("GPL");
