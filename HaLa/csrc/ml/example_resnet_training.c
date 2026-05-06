/**
 * example_resnet_training.c - Example: Training ResNet on Image Classification
 *
 * This example demonstrates:
 *   - Building a ResNet model
 *   - Setting up data loaders
 *   - Configuring optimizer and scheduler
 *   - Training with validation
 *   - Mixed precision training
 *   - Checkpointing and early stopping
 *
 * Copyright (c) HaLa Project
 */

#include "hala_models.h"
#include "hala_optimizers.h"
#include "hala_loss_functions.h"
#include "hala_training.h"
#include <stdio.h>
#include <stdlib.h>

/* ================================================================== */
/*  Loss Function Wrapper                                              */
/* ================================================================== */

hala_tensor_t* cross_entropy_loss_wrapper(
    hala_tensor_t* pred,
    hala_tensor_t* target,
    void* ctx
) {
    (void)ctx;  // Unused
    return hala_cross_entropy(pred, target, NULL, HALA_REDUCTION_MEAN, -1);
}

/* ================================================================== */
/*  Metric Function: Top-1 Accuracy                                    */
/* ================================================================== */

double accuracy_metric(
    hala_tensor_t* pred,
    hala_tensor_t* target,
    void* ctx
) {
    (void)ctx;  // Unused
    return hala_compute_accuracy(pred, target);
}

/* ================================================================== */
/*  Main Training Example                                              */
/* ================================================================== */

int main(int argc, char** argv) {
    printf("HaLa Deep Learning Example: ResNet-50 Training\n");
    printf("==============================================\n\n");

    /* ── Step 1: Create Model ──────────────────────────────────── */

    printf("Creating ResNet-50 model...\n");
    int32_t num_classes = 1000;  // ImageNet
    bool pretrained = false;

    hala_resnet_t* model = hala_resnet_create(
        HALA_RESNET_50,
        num_classes,
        pretrained
    );

    if (!model) {
        fprintf(stderr, "Failed to create model\n");
        return 1;
    }

    printf("Model created successfully\n");
    printf("Total parameters: %lld\n",
           hala_model_count_parameters(model, false));
    printf("Trainable parameters: %lld\n\n",
           hala_model_count_parameters(model, true));

    /* ── Step 2: Get Model Parameters ──────────────────────────── */

    hala_tensor_t** params = NULL;
    int32_t num_params = 0;

    hala_status_t status = hala_model_parameters(
        model,
        &params,
        &num_params
    );

    if (status != HALA_OK) {
        fprintf(stderr, "Failed to get model parameters\n");
        hala_resnet_destroy(model);
        return 1;
    }

    printf("Number of parameter tensors: %d\n\n", num_params);

    /* ── Step 3: Create Optimizer ──────────────────────────────── */

    printf("Creating AdamW optimizer...\n");

    hala_adam_optimizer_t* optimizer = hala_adamw_create(
        params,
        num_params,
        0.001,      // learning_rate
        0.9,        // beta1
        0.999,      // beta2
        1e-8,       // eps
        0.01,       // weight_decay
        false       // amsgrad
    );

    if (!optimizer) {
        fprintf(stderr, "Failed to create optimizer\n");
        free(params);
        hala_resnet_destroy(model);
        return 1;
    }

    printf("Optimizer created\n\n");

    /* ── Step 4: Create Learning Rate Scheduler ────────────────── */

    printf("Creating cosine annealing scheduler...\n");

    hala_lr_scheduler_t* scheduler = hala_scheduler_cosine_annealing_create(
        optimizer,
        HALA_OPTIM_ADAMW,
        100,        // T_max (epochs)
        1e-6        // eta_min
    );

    if (!scheduler) {
        fprintf(stderr, "Failed to create scheduler\n");
        hala_adam_destroy(optimizer);
        free(params);
        hala_resnet_destroy(model);
        return 1;
    }

    printf("Scheduler created\n\n");

    /* ── Step 5: Load Training Data ────────────────────────────── */

    printf("Loading training data...\n");

    // In a real application, you would load actual data here
    // For this example, we'll create dummy data
    int32_t num_train_samples = 1000;
    int32_t num_val_samples = 200;

    hala_tensor_t** train_data = malloc(num_train_samples * sizeof(hala_tensor_t*));
    hala_tensor_t** train_labels = malloc(num_train_samples * sizeof(hala_tensor_t*));
    hala_tensor_t** val_data = malloc(num_val_samples * sizeof(hala_tensor_t*));
    hala_tensor_t** val_labels = malloc(num_val_samples * sizeof(hala_tensor_t*));

    // Create dummy data: [3, 224, 224] images
    int64_t img_shape[] = {3, 224, 224};
    int64_t label_shape[] = {1};

    for (int32_t i = 0; i < num_train_samples; i++) {
        train_data[i] = hala_tensor_randn(3, img_shape, HALA_F32, i);
        train_labels[i] = hala_tensor_zeros(1, label_shape, HALA_I64);
    }

    for (int32_t i = 0; i < num_val_samples; i++) {
        val_data[i] = hala_tensor_randn(3, img_shape, HALA_F32, i + num_train_samples);
        val_labels[i] = hala_tensor_zeros(1, label_shape, HALA_I64);
    }

    printf("Data loaded: %d training samples, %d validation samples\n\n",
           num_train_samples, num_val_samples);

    /* ── Step 6: Create Data Loaders ───────────────────────────── */

    printf("Creating data loaders...\n");

    hala_data_loader_t* train_loader = hala_data_loader_create(
        train_data,
        train_labels,
        num_train_samples,
        32,         // batch_size
        true,       // shuffle
        42          // seed
    );

    hala_data_loader_t* val_loader = hala_data_loader_create(
        val_data,
        val_labels,
        num_val_samples,
        32,         // batch_size
        false,      // shuffle
        42          // seed
    );

    if (!train_loader || !val_loader) {
        fprintf(stderr, "Failed to create data loaders\n");
        // Cleanup...
        return 1;
    }

    printf("Data loaders created\n\n");

    /* ── Step 7: Configure Training ────────────────────────────── */

    printf("Configuring training...\n");

    hala_train_config_t config = hala_train_config_default();
    config.epochs = 100;
    config.batch_size = 32;
    config.accumulation_steps = 1;
    config.shuffle = true;

    // Mixed precision training
    config.use_amp = true;
    config.loss_scale = 1024.0f;

    // Gradient clipping
    config.clip_grad = true;
    config.max_grad_norm = 1.0;

    // Validation
    config.val_interval = 1;
    config.val_batch_size = 32;

    // Checkpointing
    config.save_checkpoints = true;
    config.checkpoint_dir = "./checkpoints";
    config.checkpoint_interval = 5;
    config.save_best_only = true;

    // Early stopping
    config.use_early_stopping = true;
    config.patience = 10;
    config.min_delta = 0.001;
    config.monitor_metric = "accuracy";

    // Logging
    config.log_interval = 10;
    config.verbose = true;

    config.seed = 42;

    printf("Training configuration:\n");
    printf("  Epochs: %d\n", config.epochs);
    printf("  Batch size: %d\n", config.batch_size);
    printf("  Mixed precision: %s\n", config.use_amp ? "enabled" : "disabled");
    printf("  Gradient clipping: %s (max norm: %.2f)\n",
           config.clip_grad ? "enabled" : "disabled", config.max_grad_norm);
    printf("  Early stopping: %s (patience: %d)\n",
           config.use_early_stopping ? "enabled" : "disabled", config.patience);
    printf("\n");

    /* ── Step 8: Create Trainer ────────────────────────────────── */

    printf("Creating trainer...\n");

    hala_trainer_t* trainer = hala_trainer_create(
        model,
        optimizer,
        HALA_OPTIM_ADAMW,
        scheduler,
        train_loader,
        val_loader,
        cross_entropy_loss_wrapper,
        NULL,
        accuracy_metric,
        NULL,
        &config
    );

    if (!trainer) {
        fprintf(stderr, "Failed to create trainer\n");
        // Cleanup...
        return 1;
    }

    printf("Trainer created\n\n");

    /* ── Step 9: Train Model ───────────────────────────────────── */

    printf("Starting training...\n");
    printf("==============================================\n\n");

    status = hala_trainer_fit(trainer);

    if (status != HALA_OK) {
        fprintf(stderr, "Training failed with status: %d\n", status);
        // Cleanup...
        return 1;
    }

    printf("\n==============================================\n");
    printf("Training completed successfully!\n\n");

    /* ── Step 10: Print Training History ───────────────────────── */

    printf("Training History:\n");
    hala_training_history_print(trainer->history);
    printf("\n");

    /* ── Step 11: Save Final Model ─────────────────────────────── */

    printf("Saving final model...\n");

    status = hala_model_save_weights(model, "./final_model.hala");

    if (status == HALA_OK) {
        printf("Model saved to ./final_model.hala\n\n");
    } else {
        fprintf(stderr, "Failed to save model\n");
    }

    /* ── Step 12: Evaluate on Test Set ─────────────────────────── */

    printf("Evaluating model on validation set...\n");

    hala_eval_result_t* eval_result = hala_evaluate_model(
        model,
        val_loader,
        cross_entropy_loss_wrapper,
        NULL,
        num_classes
    );

    if (eval_result) {
        printf("\nEvaluation Results:\n");
        hala_eval_result_print(eval_result);
        hala_eval_result_destroy(eval_result);
    }

    /* ── Step 13: Cleanup ───────────────────────────────────────── */

    printf("\nCleaning up...\n");

    hala_trainer_destroy(trainer);
    hala_data_loader_destroy(train_loader);
    hala_data_loader_destroy(val_loader);
    hala_scheduler_destroy(scheduler);
    hala_adam_destroy(optimizer);

    for (int32_t i = 0; i < num_train_samples; i++) {
        hala_tensor_decref(train_data[i]);
        hala_tensor_decref(train_labels[i]);
    }

    for (int32_t i = 0; i < num_val_samples; i++) {
        hala_tensor_decref(val_data[i]);
        hala_tensor_decref(val_labels[i]);
    }

    free(train_data);
    free(train_labels);
    free(val_data);
    free(val_labels);
    free(params);

    hala_resnet_destroy(model);

    printf("Done!\n");

    return 0;
}
