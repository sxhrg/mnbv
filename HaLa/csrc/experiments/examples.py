"""
HaLa实验管理系统使用示例
"""

from experiments import *
import time

def example_basic_usage():
    """基本使用示例"""
    print("=== 基本使用示例 ===")

    # 创建实验
    exp = create_experiment("mnist_training", "MNIST分类实验")
    set_experiment(exp)

    # 设置参数
    log_params({
        'learning_rate': 0.001,
        'batch_size': 32,
        'epochs': 10,
        'optimizer': 'adam'
    })

    # 设置标签
    exp.set_tags({
        'model': 'cnn',
        'dataset': 'mnist',
        'framework': 'pytorch'
    })

    # 启动实验
    exp.start()

    # 模拟训练过程
    for epoch in range(10):
        train_loss = 1.0 / (epoch + 1)
        train_acc = epoch * 0.1

        log_metrics({
            'train_loss': train_loss,
            'train_accuracy': train_acc
        }, step=epoch)

        # 验证
        val_loss = train_loss + 0.1
        val_acc = train_acc - 0.05

        log_metrics({
            'val_loss': val_loss,
            'val_accuracy': val_acc
        }, step=epoch)

        print(f"Epoch {epoch}: train_loss={train_loss:.4f}, val_acc={val_acc:.4f}")

    # 保存模型
    exp.log_model('/path/to/model.pth', {
        'architecture': 'CNN',
        'input_size': '28x28',
        'num_classes': 10
    })

    # 完成实验
    exp.finish()
    print(f"实验完成: {exp.name}\n")

def example_pytorch_integration():
    """PyTorch集成示例"""
    print("=== PyTorch集成示例 ===")

    try:
        import torch
        import torch.nn as nn
        import torch.optim as optim

        # 创建实验
        exp = create_experiment("pytorch_experiment", "PyTorch训练示例")
        set_experiment(exp)

        # 定义简单模型
        class SimpleModel(nn.Module):
            def __init__(self):
                super().__init__()
                self.fc = nn.Linear(10, 2)

            def forward(self, x):
                return self.fc(x)

        model = SimpleModel()

        # 监控模型
        watch_model(exp, model)

        # 设置训练参数
        log_params({
            'learning_rate': 0.01,
            'optimizer': 'sgd',
            'momentum': 0.9
        })

        exp.start()

        # 创建回调
        callback = ExperimentCallback(exp)

        # 模拟训练
        for epoch in range(5):
            metrics = {
                'loss': 1.0 / (epoch + 1),
                'accuracy': epoch * 0.15
            }
            callback.on_epoch_end(epoch, metrics)
            print(f"Epoch {epoch}: {metrics}")

        exp.finish()
        print("PyTorch实验完成\n")

    except ImportError:
        print("PyTorch未安装，跳过此示例\n")

def example_hyperparameter_tuning():
    """超参数调优示例"""
    print("=== 超参数调优示例 ===")

    learning_rates = [0.001, 0.01, 0.1]
    batch_sizes = [16, 32, 64]

    best_acc = 0
    best_config = None

    for lr in learning_rates:
        for bs in batch_sizes:
            # 为每个配置创建实验
            exp = create_experiment(
                f"tuning_lr{lr}_bs{bs}",
                f"调优实验: lr={lr}, batch_size={bs}"
            )
            set_experiment(exp)

            # 设置参数
            log_params({
                'learning_rate': lr,
                'batch_size': bs
            })

            exp.start()

            # 模拟训练
            final_acc = 0.5 + (lr * 10) + (bs / 100)

            for epoch in range(5):
                acc = final_acc * (epoch + 1) / 5
                log_metric('accuracy', acc, epoch)

            exp.finish()

            # 跟踪最佳配置
            if final_acc > best_acc:
                best_acc = final_acc
                best_config = {'lr': lr, 'bs': bs}

            print(f"lr={lr}, bs={bs}: final_acc={final_acc:.4f}")

    print(f"\n最佳配置: {best_config}, 准确率: {best_acc:.4f}\n")

def example_checkpoint_management():
    """检查点管理示例"""
    print("=== 检查点管理示例 ===")

    exp = create_experiment("checkpoint_example", "检查点管理示例")
    set_experiment(exp)

    log_params({
        'learning_rate': 0.001,
        'save_frequency': 5
    })

    exp.start()

    best_loss = float('inf')

    for epoch in range(20):
        loss = 1.0 / (epoch + 1)
        acc = epoch * 0.05

        log_metrics({
            'loss': loss,
            'accuracy': acc
        }, step=epoch)

        # 每5个epoch保存检查点
        if epoch % 5 == 0:
            exp.log_checkpoint(
                f'/path/to/checkpoint_epoch{epoch}.pth',
                epoch,
                {'loss': loss, 'accuracy': acc}
            )
            print(f"保存检查点: epoch {epoch}")

        # 保存最佳模型
        if loss < best_loss:
            best_loss = loss
            exp.log_model(
                '/path/to/best_model.pth',
                {'epoch': epoch, 'loss': loss, 'accuracy': acc}
            )
            print(f"保存最佳模型: epoch {epoch}, loss={loss:.4f}")

    exp.finish()
    print("检查点管理示例完成\n")

def example_experiment_comparison():
    """实验对比示例"""
    print("=== 实验对比示例 ===")

    models = ['resnet18', 'resnet34', 'resnet50']
    results = {}

    for model_name in models:
        exp = create_experiment(
            f"comparison_{model_name}",
            f"对比实验: {model_name}"
        )
        set_experiment(exp)

        log_params({
            'model': model_name,
            'learning_rate': 0.001,
            'batch_size': 32
        })

        exp.set_tag('experiment_type', 'comparison')
        exp.start()

        # 模拟不同模型的性能
        if model_name == 'resnet18':
            final_acc = 0.85
        elif model_name == 'resnet34':
            final_acc = 0.88
        else:
            final_acc = 0.91

        for epoch in range(10):
            acc = final_acc * (epoch + 1) / 10
            log_metric('accuracy', acc, epoch)

        results[model_name] = final_acc
        exp.finish()

    # 显示对比结果
    print("\n模型对比结果:")
    for model, acc in sorted(results.items(), key=lambda x: x[1], reverse=True):
        print(f"  {model}: {acc:.4f}")
    print()

def example_distributed_training():
    """分布式训练示例"""
    print("=== 分布式训练示例 ===")

    exp = create_experiment("distributed_training", "分布式训练示例")
    set_experiment(exp)

    # 模拟4个GPU的分布式训练
    num_gpus = 4

    log_params({
        'num_gpus': num_gpus,
        'learning_rate': 0.001 * num_gpus,  # 线性缩放学习率
        'batch_size': 32 * num_gpus,
        'distributed_backend': 'nccl'
    })

    exp.set_tags({
        'training_type': 'distributed',
        'num_nodes': 1,
        'gpus_per_node': num_gpus
    })

    exp.start()

    # 模拟训练
    for epoch in range(10):
        # 每个GPU的损失
        gpu_losses = [1.0 / (epoch + 1 + i * 0.1) for i in range(num_gpus)]
        avg_loss = sum(gpu_losses) / len(gpu_losses)

        log_metrics({
            'avg_loss': avg_loss,
            'throughput': 1000 * num_gpus  # 样本/秒
        }, step=epoch)

        print(f"Epoch {epoch}: avg_loss={avg_loss:.4f}, throughput={1000*num_gpus}")

    exp.finish()
    print("分布式训练示例完成\n")

def example_error_handling():
    """错误处理示例"""
    print("=== 错误处理示例 ===")

    exp = create_experiment("error_handling", "错误处理示例")
    set_experiment(exp)

    log_params({
        'learning_rate': 0.001,
        'batch_size': 32
    })

    exp.start()

    try:
        # 模拟训练过程
        for epoch in range(5):
            loss = 1.0 / (epoch + 1)
            log_metric('loss', loss, epoch)

            # 模拟错误
            if epoch == 3:
                raise ValueError("模拟的训练错误")

    except Exception as e:
        # 标记实验失败
        exp.fail(str(e))
        print(f"实验失败: {e}")
        print(f"实验状态: {exp.status}\n")

def main():
    """运行所有示例"""
    print("HaLa实验管理系统使用示例\n")
    print("=" * 50)
    print()

    example_basic_usage()
    example_pytorch_integration()
    example_hyperparameter_tuning()
    example_checkpoint_management()
    example_experiment_comparison()
    example_distributed_training()
    example_error_handling()

    print("=" * 50)
    print("所有示例运行完成!")

if __name__ == "__main__":
    main()
