#define _CRT_SECURE_NO_WARNINGS
#pragma warning(disable: 6031 6262 6386 6387 26451 26812 6001 6054)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"

#ifdef _WIN32
#define snprintf _snprintf
#endif

// 结构体定义
typedef struct {
    int rating;
    char color[20];
    char title[50];
} UserInfo;

typedef struct {
    int contestId;
    char contestName[200];
    long long startTime;
    int oldRating;
    int newRating;
    int rank;
    int ratingChange;
} ContestHistory;

typedef struct {
    int contestId;
    char problemIndex[10];
    long long submissionTime;
} Submission;

// 函数声明
static int fetch_json(const char* url, const char* filename);
static char* read_file(const char* filename);
static UserInfo get_user_info(const char* handle);
static ContestHistory* get_rating_history(const char* handle, int* count);
static Submission* get_submissions(const char* handle, int* count);
static int get_contest_list(cJSON** contests, int* count);
static long long get_contest_end_time(int contestId, cJSON* contests, int contest_count);
static void generate_html(const char* handle, UserInfo user, ContestHistory* history, int history_count, Submission* subs, int sub_count, cJSON* contests, int contest_count);

// 工具函数
static int fetch_json(const char* url, const char* filename) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "curl -s --max-time 30 \"%s\" -o %s", url, filename);
    return system(cmd);
}

static char* read_file(const char* filename) {
    FILE* fp = fopen(filename, "rb");
    if (!fp) return NULL;
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    char* content = (char*)malloc((size_t)size + 1);
    if (!content) {
        fclose(fp);
        return NULL;
    }
    size_t bytes_read = fread(content, 1, (size_t)size, fp);
    if (bytes_read != (size_t)size) {
        free(content);
        fclose(fp);
        return NULL;
    }
    content[size] = '\0';
    fclose(fp);
    return content;
}

static UserInfo get_user_info(const char* handle) {
    UserInfo user = { 0, "", "" };
    char url[256];
    snprintf(url, sizeof(url), "https://codeforces.com/api/user.info?handles=%s", handle);
    if (fetch_json(url, "user_info.json") != 0) return user;
    char* content = read_file("user_info.json");
    if (!content) return user;
    cJSON* json = cJSON_Parse(content);
    free(content);
    if (!json) return user;
    cJSON* status = cJSON_GetObjectItem(json, "status");
    if (status && cJSON_IsString(status) && strcmp(status->valuestring, "OK") == 0) {
        cJSON* result = cJSON_GetObjectItem(json, "result");
        if (result && cJSON_IsArray(result) && cJSON_GetArraySize(result) > 0) {
            cJSON* user_data = cJSON_GetArrayItem(result, 0);
            cJSON* rating = cJSON_GetObjectItem(user_data, "rating");
            if (rating && cJSON_IsNumber(rating)) {
                user.rating = rating->valueint;
            }
        }
    }
    cJSON_Delete(json);

    // 设置颜色和头衔
    if (user.rating >= 3000) {
        strcpy(user.color, "#FF0000");
        strcpy(user.title, "Legendary Grandmaster");
    }
    else if (user.rating >= 2600) {
        strcpy(user.color, "#FF8C00");
        strcpy(user.title, "International Grandmaster");
    }
    else if (user.rating >= 2400) {
        strcpy(user.color, "#AA0000");
        strcpy(user.title, "Grandmaster");
    }
    else if (user.rating >= 2300) {
        strcpy(user.color, "#8A2BE2");
        strcpy(user.title, "International Master");
    }
    else if (user.rating >= 2100) {
        strcpy(user.color, "#0000FF");
        strcpy(user.title, "Master");
    }
    else if (user.rating >= 1900) {
        strcpy(user.color, "#0000FF");
        strcpy(user.title, "Expert");
    }
    else if (user.rating >= 1600) {
        strcpy(user.color, "#03A89E");
        strcpy(user.title, "Specialist");
    }
    else if (user.rating >= 1400) {
        strcpy(user.color, "#008000");
        strcpy(user.title, "Pupil");
    }
    else if (user.rating >= 1200) {
        strcpy(user.color, "#008000");
        strcpy(user.title, "Newbie");
    }
    else {
        strcpy(user.color, "#808080");
        strcpy(user.title, "Newbie");
    }
    return user;
}

static ContestHistory* get_rating_history(const char* handle, int* count) {
    *count = 0;
    char url[256];
    snprintf(url, sizeof(url), "https://codeforces.com/api/user.rating?handle=%s", handle);
    if (fetch_json(url, "user_rating.json") != 0) return NULL;
    char* content = read_file("user_rating.json");
    if (!content) return NULL;
    cJSON* json = cJSON_Parse(content);
    free(content);
    if (!json) return NULL;
    cJSON* status = cJSON_GetObjectItem(json, "status");
    if (!status || !cJSON_IsString(status) || strcmp(status->valuestring, "OK") != 0) {
        cJSON_Delete(json);
        return NULL;
    }
    cJSON* result = cJSON_GetObjectItem(json, "result");
    if (!result || !cJSON_IsArray(result)) {
        cJSON_Delete(json);
        return NULL;
    }
    *count = cJSON_GetArraySize(result);
    if (*count == 0) {
        cJSON_Delete(json);
        return NULL;
    }
    ContestHistory* history = (ContestHistory*)malloc(sizeof(ContestHistory) * (*count));
    if (!history) {
        cJSON_Delete(json);
        return NULL;
    }
    for (int i = 0; i < *count; i++) {
        cJSON* item = cJSON_GetArrayItem(result, i);
        cJSON* contestId = cJSON_GetObjectItem(item, "contestId");
        cJSON* contestName = cJSON_GetObjectItem(item, "contestName");
        cJSON* rank = cJSON_GetObjectItem(item, "rank");
        cJSON* oldRating = cJSON_GetObjectItem(item, "oldRating");
        cJSON* newRating = cJSON_GetObjectItem(item, "newRating");
        cJSON* ratingUpdateTimeSeconds = cJSON_GetObjectItem(item, "ratingUpdateTimeSeconds");

        if (contestId && cJSON_IsNumber(contestId)) history[i].contestId = contestId->valueint;
        if (contestName && cJSON_IsString(contestName)) strncpy(history[i].contestName, contestName->valuestring, 199);
        history[i].contestName[199] = '\0';
        if (rank && cJSON_IsNumber(rank)) history[i].rank = rank->valueint;
        if (oldRating && cJSON_IsNumber(oldRating)) history[i].oldRating = oldRating->valueint;
        if (newRating && cJSON_IsNumber(newRating)) history[i].newRating = newRating->valueint;
        if (ratingUpdateTimeSeconds && cJSON_IsNumber(ratingUpdateTimeSeconds)) history[i].startTime = ratingUpdateTimeSeconds->valueint;
        history[i].ratingChange = history[i].newRating - history[i].oldRating;
    }
    cJSON_Delete(json);
    return history;
}

static Submission* get_submissions(const char* handle, int* count) {
    *count = 0;
    char url[256];
    snprintf(url, sizeof(url), "https://codeforces.com/api/user.status?handle=%s&from=1&count=10000", handle);
    if (fetch_json(url, "user_status.json") != 0) return NULL;
    char* content = read_file("user_status.json");
    if (!content) return NULL;
    cJSON* json = cJSON_Parse(content);
    free(content);
    if (!json) return NULL;
    cJSON* status = cJSON_GetObjectItem(json, "status");
    if (!status || !cJSON_IsString(status) || strcmp(status->valuestring, "OK") != 0) {
        cJSON_Delete(json);
        return NULL;
    }
    cJSON* result = cJSON_GetObjectItem(json, "result");
    if (!result || !cJSON_IsArray(result)) {
        cJSON_Delete(json);
        return NULL;
    }
    int total = cJSON_GetArraySize(result);
    if (total == 0) {
        cJSON_Delete(json);
        return NULL;
    }
    Submission* subs = (Submission*)malloc(sizeof(Submission) * total);
    if (!subs) {
        cJSON_Delete(json);
        return NULL;
    }
    int valid_count = 0;
    for (int i = 0; i < total; i++) {
        cJSON* item = cJSON_GetArrayItem(result, i);
        cJSON* contestId = cJSON_GetObjectItem(item, "contestId");
        cJSON* problem = cJSON_GetObjectItem(item, "problem");
        cJSON* verdict = cJSON_GetObjectItem(item, "verdict");
        cJSON* creationTimeSeconds = cJSON_GetObjectItem(item, "creationTimeSeconds");
        if (!contestId || !problem || !verdict || !creationTimeSeconds) continue;
        if (!cJSON_IsNumber(contestId)) continue;
        if (!cJSON_IsString(verdict) || strcmp(verdict->valuestring, "OK") != 0) continue;
        subs[valid_count].contestId = contestId->valueint;
        if (cJSON_IsNumber(creationTimeSeconds)) subs[valid_count].submissionTime = creationTimeSeconds->valueint;
        cJSON* index = cJSON_GetObjectItem(problem, "index");
        if (index && cJSON_IsString(index)) strncpy(subs[valid_count].problemIndex, index->valuestring, 9);
        else strcpy(subs[valid_count].problemIndex, "?");
        subs[valid_count].problemIndex[9] = '\0';
        valid_count++;
    }
    *count = valid_count;
    cJSON_Delete(json);
    if (valid_count == 0) {
        free(subs);
        return NULL;
    }
    return subs;
}

static int get_contest_list(cJSON** contests, int* count) {
    if (fetch_json("https://codeforces.com/api/contest.list", "contest_list.json") != 0) return -1;
    char* content = read_file("contest_list.json");
    if (!content) return -1;
    cJSON* json = cJSON_Parse(content);
    free(content);
    if (!json) return -1;
    cJSON* status = cJSON_GetObjectItem(json, "status");
    if (!status || !cJSON_IsString(status) || strcmp(status->valuestring, "OK") != 0) {
        cJSON_Delete(json);
        return -1;
    }
    *contests = cJSON_GetObjectItem(json, "result");
    if (!*contests || !cJSON_IsArray(*contests)) {
        cJSON_Delete(json);
        return -1;
    }
    *count = cJSON_GetArraySize(*contests);
    return 0;
}

static long long get_contest_end_time(int contestId, cJSON* contests, int contest_count) {
    if (!contests) return 0;
    for (int i = 0; i < contest_count; i++) {
        cJSON* contest = cJSON_GetArrayItem(contests, i);
        if (!contest) continue;
        cJSON* id = cJSON_GetObjectItem(contest, "id");
        if (id && cJSON_IsNumber(id) && id->valueint == contestId) {
            cJSON* startTime = cJSON_GetObjectItem(contest, "startTimeSeconds");
            cJSON* duration = cJSON_GetObjectItem(contest, "durationSeconds");
            if (startTime && cJSON_IsNumber(startTime) && duration && cJSON_IsNumber(duration)) {
                return (long long)startTime->valueint + (long long)duration->valueint;
            }
            break;
        }
    }
    return 0;
}

// 生成详细的用户报告（独立文件）
static void generate_html(const char* handle, UserInfo user, ContestHistory* history, int history_count, Submission* subs, int sub_count, cJSON* contests, int contest_count) {
    FILE* fp = fopen("report.html", "w");
    if (!fp) return;

    // 计算统计数据
    int total_matches = history_count;
    int max_rating = 0;
    int recent_matches = 0;
    int recent_max = 0;
    long long now = time(NULL);
    long long days_180_ago = now - 180LL * 24 * 3600;
    for (int i = 0; i < history_count; i++) {
        if (history[i].newRating > max_rating) max_rating = history[i].newRating;
        if (history[i].startTime >= days_180_ago) {
            recent_matches++;
            if (history[i].newRating > recent_max) recent_max = history[i].newRating;
        }
    }

    fprintf(fp, "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"UTF-8\">\n");
    fprintf(fp, "<title>Codeforces User Analysis - %s</title>\n", handle);
    fprintf(fp, "<style>\n");
    fprintf(fp, "body{font-family:'Segoe UI',Arial;background:#f0f2f5;padding:20px;}\n");
    fprintf(fp, ".container{max-width:1300px;margin:0 auto;}\n");
    fprintf(fp, ".user-card{background:linear-gradient(135deg,#1a1a2e,#16213e);border-radius:15px;padding:25px;margin-bottom:25px;color:white;}\n");
    fprintf(fp, ".user-id{font-size:42px;font-weight:bold;color:%s;}\n", user.color);
    fprintf(fp, ".stats-grid{display:grid;grid-template-columns:repeat(4,1fr);gap:15px;margin-bottom:25px;}\n");
    fprintf(fp, ".stat-card{background:white;border-radius:12px;padding:18px;text-align:center;box-shadow:0 2px 8px rgba(0,0,0,0.1);}\n");
    fprintf(fp, ".stat-value{font-size:32px;font-weight:bold;color:#1a1a2e;}\n");
    fprintf(fp, ".stat-label{font-size:13px;color:#666;}\n");
    fprintf(fp, ".table-wrapper{background:white;border-radius:12px;overflow-x:auto;}\n");
    fprintf(fp, "table{width:100%%;border-collapse:collapse;font-size:13px;}\n");
    fprintf(fp, "th{background:#1a1a2e;color:white;padding:12px;}\n");
    fprintf(fp, "td{padding:10px;border-bottom:1px solid #e0e0e0;text-align:center;}\n");
    fprintf(fp, "tr:hover{background:#f5f5f5;}\n");
    fprintf(fp, ".positive{color:#28a745;font-weight:bold;}\n");
    fprintf(fp, ".negative{color:#dc3545;font-weight:bold;}\n");
    fprintf(fp, ".solved{display:inline-block;background:#28a745;color:white;border-radius:3px;padding:2px 5px;font-size:11px;margin:1px;}\n");
    fprintf(fp, ".practiced{display:inline-block;background:#fd7e14;color:white;border-radius:3px;padding:2px 5px;font-size:11px;margin:1px;}\n");
    fprintf(fp, ".legend{margin-bottom:15px;font-size:12px;padding:10px;background:#f8f9fa;border-radius:5px;}\n");
    fprintf(fp, "</style>\n</head>\n<body>\n<div class=\"container\">\n");

    // 用户卡片
    fprintf(fp, "<div class=\"user-card\">\n<div class=\"user-id\">%s</div>\n", handle);
    fprintf(fp, "<div>Current Rating: <strong>%d</strong> | Title: %s</div>\n</div>\n", user.rating, user.title);

    // 统计卡片
    fprintf(fp, "<div class=\"stats-grid\">\n");
    fprintf(fp, "<div class=\"stat-card\"><div class=\"stat-value\">%d</div><div class=\"stat-label\">Total Contests</div></div>\n", total_matches);
    fprintf(fp, "<div class=\"stat-card\"><div class=\"stat-value\">%d</div><div class=\"stat-label\">Peak Rating</div></div>\n", max_rating);
    fprintf(fp, "<div class=\"stat-card\"><div class=\"stat-value\">%d</div><div class=\"stat-label\">Contests (180d)</div></div>\n", recent_matches);
    fprintf(fp, "<div class=\"stat-card\"><div class=\"stat-value\">%d</div><div class=\"stat-label\">Peak Rating (180d)</div></div>\n", recent_max);
    fprintf(fp, "</div>\n");

    // 表格
    fprintf(fp, "<div class=\"table-wrapper\">\n<h3>Contest History</h3>\n");
    fprintf(fp, "<div class=\"legend\"> Legend: <span class=\"solved\">A</span> = Solved in contest &nbsp; <span class=\"practiced\">A</span> = Solved after contest</div>\n");
    fprintf(fp, "<table>\n<thead>\n");
    fprintf(fp, "<tr>\n<th>Contest Name</th>\n<th>Date</th>\n<th>Rating Before</th>\n<th>Rating After</th>\n<th>Change</th>\n<th>Rank</th>\n<th>Practice Status</th>\n");
    fprintf(fp, "</tr>\n</thead>\n<tbody>\n");

    // 遍历比赛（倒序，只显示最近50场）
    int start = history_count - 1;
    int end = history_count - 50;
    if (end < 0) end = 0;
    for (int i = start; i >= end; i--) {
        ContestHistory* c = &history[i];
        char time_str[64];
        time_t t = (time_t)c->startTime;
        strftime(time_str, sizeof(time_str), "%Y-%m-%d", localtime(&t));

        long long contestEndTime = get_contest_end_time(c->contestId, contests, contest_count);

        // 收集题目（A-H）
        int solved_status[8] = { 0 }; // 0未过,1赛中过,2补题过
        for (int j = 0; j < sub_count; j++) {
            if (subs[j].contestId == c->contestId) {
                char letter = subs[j].problemIndex[0];
                int idx = letter - 'A';
                if (idx >= 0 && idx < 8 && solved_status[idx] == 0) {
                    if (contestEndTime > 0 && subs[j].submissionTime > contestEndTime) {
                        solved_status[idx] = 2;  // 补题过
                    }
                    else {
                        solved_status[idx] = 1;  // 赛中过
                    }
                }
            }
        }

        // 生成徽章
        char badges[500] = "";
        char temp[100];
        int has_any = 0;
        for (int k = 0; k < 8; k++) {
            if (solved_status[k] == 1) {
                snprintf(temp, sizeof(temp), "<span class=\"solved\">%c</span> ", 'A' + k);
                strcat(badges, temp);
                has_any = 1;
            }
            else if (solved_status[k] == 2) {
                snprintf(temp, sizeof(temp), "<span class=\"practiced\">%c</span> ", 'A' + k);
                strcat(badges, temp);
                has_any = 1;
            }
        }
        if (!has_any) {
            strcpy(badges, "-");
        }

        // 等级分变化样式
        char change_class[10] = "";
        char change_sign[10] = "";
        if (c->ratingChange > 0) {
            strcpy(change_class, "positive");
            snprintf(change_sign, sizeof(change_sign), "+%d", c->ratingChange);
        }
        else {
            strcpy(change_class, "negative");
            snprintf(change_sign, sizeof(change_sign), "%d", c->ratingChange);
        }

        const char* rating_color = "#333";
        if (c->newRating >= 3000) rating_color = "#FF0000";
        else if (c->newRating >= 2400) rating_color = "#FF8C00";
        else if (c->newRating >= 1900) rating_color = "#0000FF";
        else if (c->newRating >= 1600) rating_color = "#03A89E";
        else if (c->newRating >= 1400) rating_color = "#008000";

        // 截断过长比赛名
        char short_name[200];
        if (strlen(c->contestName) > 45) {
            strncpy(short_name, c->contestName, 42);
            short_name[42] = '\0';
            strcat(short_name, "...");
        }
        else {
            strcpy(short_name, c->contestName);
        }

        fprintf(fp, "<tr>\n");
        fprintf(fp, "<td style=\"text-align:left\">%s</span></td>\n", short_name);
        fprintf(fp, "<td>%s</span></td>\n", time_str);
        fprintf(fp, "<td>%d</span></td>\n", c->oldRating);
        fprintf(fp, "<td style=\"color:%s;\">%d</span></td>\n", rating_color, c->newRating);
        fprintf(fp, "<td class=\"%s\">%s</span></td>\n", change_class, change_sign);
        fprintf(fp, "<td><strong>%d</strong></span></td>\n", c->rank);
        fprintf(fp, "<td>%s</span></td>\n", badges);
        fprintf(fp, "</tr>\n");
    }

    fprintf(fp, "</tbody>\n");
    fprintf(fp, "</table>\n");
    fprintf(fp, "</div>\n");
    fprintf(fp, "</div>\n");
    fprintf(fp, "</body>\n</html>\n");
    fclose(fp);
    printf("  HTML report generated: report.html\n");
}

int main() {
    char handle[100];
    int mode = 0;

    printf("========================================\n");
    printf("   Codeforces User Analysis Tool\n");
    printf("========================================\n");
    printf("Select mode:\n");
    printf("1. Single user mode\n");
    printf("2. Multi-user mode (read users.txt)\n");
    printf("Select (1/2): ");
    scanf("%d", &mode);

    if (mode == 1) {
        printf("Enter Codeforces user ID: ");
        scanf("%99s", handle);

        printf("\nFetching data...\n");

        UserInfo user = get_user_info(handle);
        int history_count = 0;
        ContestHistory* history = get_rating_history(handle, &history_count);
        int sub_count = 0;
        Submission* subs = get_submissions(handle, &sub_count);

        if (history_count == 0) {
            printf("Error: No contest records found for user %s\n", handle);
            if (history) free(history);
            if (subs) free(subs);
            return 1;
        }

        cJSON* contests = NULL;
        int contest_count = 0;
        get_contest_list(&contests, &contest_count);

        printf("Done! Found %d contest records\n", history_count);
        printf("Found %d accepted submissions\n", sub_count);

        generate_html(handle, user, history, history_count, subs, sub_count, contests, contest_count);

        free(history);
        if (subs) free(subs);
        if (contests) cJSON_Delete(contests);
    }
    else if (mode == 2) {
        printf("\nMulti-user mode - reading users.txt...\n");
        FILE* fp = fopen("users.txt", "r");
        if (!fp) {
            printf("Error: users.txt not found!\n");
            printf("Please create users.txt with one username per line\n");
            return 1;
        }
        char users[100][100];
        int user_count = 0;
        while (fgets(users[user_count], sizeof(users[0]), fp) && user_count < 100) {
            char* nl = strchr(users[user_count], '\n');
            if (nl) *nl = '\0';
            if (strlen(users[user_count]) > 0) user_count++;
        }
        fclose(fp);
        printf("Found %d users\n", user_count);

        // 获取比赛列表（所有用户共用，只需获取一次）
        cJSON* contests = NULL;
        int contest_count = 0;
        get_contest_list(&contests, &contest_count);

        // 存储每个用户的统计数据，用于生成列表页
        struct UserStats {
            char handle[100];
            int rating;
            char title[50];
            char color[20];
            int totalMatches;
            int peakRating;
            int recentMatches;
            int recentPeak;
        } stats[100];
        int stats_count = 0;

        for (int i = 0; i < user_count; i++) {
            printf("\n  Processing %s...\n", users[i]);

            UserInfo info = get_user_info(users[i]);
            int history_count = 0;
            ContestHistory* history = get_rating_history(users[i], &history_count);
            int sub_count = 0;
            Submission* subs = get_submissions(users[i], &sub_count);

            if (history_count == 0) {
                printf("    Warning: No contest records for %s, skipping.\n", users[i]);
                free(history);
                if (subs) free(subs);
                continue;
            }

            // 计算统计数据
            int totalMatches = history_count;
            int peakRating = 0;
            int recentMatches = 0;
            int recentPeak = 0;
            long long now = time(NULL);
            long long days_180_ago = now - 180LL * 24 * 3600;
            for (int j = 0; j < history_count; j++) {
                if (history[j].newRating > peakRating) peakRating = history[j].newRating;
                if (history[j].startTime >= days_180_ago) {
                    recentMatches++;
                    if (history[j].newRating > recentPeak) recentPeak = history[j].newRating;
                }
            }

            // 保存到 stats 数组
            strcpy(stats[stats_count].handle, users[i]);
            stats[stats_count].rating = info.rating;
            strcpy(stats[stats_count].title, info.title);
            strcpy(stats[stats_count].color, info.color);
            stats[stats_count].totalMatches = totalMatches;
            stats[stats_count].peakRating = peakRating;
            stats[stats_count].recentMatches = recentMatches;
            stats[stats_count].recentPeak = recentPeak;
            stats_count++;

            printf("    Found %d contests, %d submissions\n", history_count, sub_count);

            // 生成详细报告（独立文件）
            generate_html(users[i], info, history, history_count, subs, sub_count, contests, contest_count);
            char filename[256];
            snprintf(filename, sizeof(filename), "%s.html", users[i]);
            rename("report.html", filename);
            printf("    Generated %s\n", filename);

            free(history);
            if (subs) free(subs);
        }

        if (contests) cJSON_Delete(contests);

        // 生成用户列表页面 users_list.html
        FILE* list_fp = fopen("users_list.html", "w");
        if (list_fp) {
            fprintf(list_fp, "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"UTF-8\">\n");
            fprintf(list_fp, "<title>Codeforces Users List</title>\n");
            fprintf(list_fp, "<style>\n");
            fprintf(list_fp, "body{font-family:'Segoe UI',Arial;background:#f0f2f5;padding:20px;}\n");
            fprintf(list_fp, ".container{max-width:1000px;margin:0 auto;}\n");
            fprintf(list_fp, "h1{color:#1a1a2e;text-align:center;}\n");
            fprintf(list_fp, "table{width:100%%;border-collapse:collapse;background:white;border-radius:12px;overflow:hidden;box-shadow:0 2px 8px rgba(0,0,0,0.1);}\n");
            fprintf(list_fp, "th{background:#1a1a2e;color:white;padding:12px;}\n");
            fprintf(list_fp, "td{padding:10px;border-bottom:1px solid #e0e0e0;text-align:center;}\n");
            fprintf(list_fp, "tr:hover{background:#f5f5f5;}\n");
            fprintf(list_fp, "a{text-decoration:none;font-weight:bold;}\n");
            fprintf(list_fp, "</style>\n</head>\n<body>\n<div class=\"container\">\n");
            fprintf(list_fp, "<h1>📊 Codeforces Users Overview</h1>\n");
            fprintf(list_fp, "<table>\n<thead>\n");
            fprintf(list_fp, "<tr>\n<th>User</th>\n<th>Current Rating</th>\n<th>Title</th>\n<th>Total Contests</th>\n<th>Peak Rating</th>\n<th>Contests (180d)</th>\n<th>Peak Rating (180d)</th>\n");
            fprintf(list_fp, "</tr>\n</thead>\n<tbody>\n");

            for (int i = 0; i < stats_count; i++) {
                fprintf(list_fp, "<tr>\n");
                fprintf(list_fp, "<td style=\"text-align:center;\"><a href=\"%s.html\" style=\"color:%s;\">%s</a></span></td>\n",
                    stats[i].handle, stats[i].color, stats[i].handle);
                fprintf(list_fp, "<td style=\"color:%s;\">%d</span></td>\n", stats[i].color, stats[i].rating);
                fprintf(list_fp, "<td>%s</span></td>\n", stats[i].title);
                fprintf(list_fp, "<td>%d</span></td>\n", stats[i].totalMatches);
                fprintf(list_fp, "<td>%d</span></td>\n", stats[i].peakRating);
                fprintf(list_fp, "<td>%d</span></td>\n", stats[i].recentMatches);
                fprintf(list_fp, "<td>%d</span></td>\n", stats[i].recentPeak);
                fprintf(list_fp, "</tr>\n");
            }

            fprintf(list_fp, "</tbody>\n");
            fprintf(list_fp, "</table>\n");
            fprintf(list_fp, "</div>\n</body>\n</html>\n");
            fclose(list_fp);
            printf("\n✅ Generated users_list.html with %d users\n", stats_count);
        }
        else {
            printf("Error: cannot create users_list.html\n");
        }

        printf("\nAll reports generated.\n");
    }
    else {
        printf("Invalid selection!\n");
    }

    printf("\nDone! Open users_list.html (multi-user) or report.html (single-user) in browser.\n");
    return 0;
}