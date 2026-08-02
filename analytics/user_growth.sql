-- User growth report queries (EnglishStudy Supabase project: ryoyvpayoacgeqgoehgk)
-- Feeds analytics/user_growth.html. Snapshot taken 2026-08-02.

-- 1. Headline totals
select
  (select count(*) from auth.users)                              as total_users,
  (select min(created_at)::date from auth.users)                 as first_signup,
  (select max(created_at)::date from auth.users)                 as last_signup,
  (select count(distinct user_id) from public.user_activity_logs
     where active_date >= date_trunc('month', current_date))     as mau_current;

-- 2. Daily cumulative registered users (the headline curve)
with d as (
  select generate_series('2026-01-23'::date, current_date, interval '1 day')::date as day
),
s as (
  select created_at::date as day, count(*) as n from auth.users group by 1
)
select d.day, sum(coalesce(s.n, 0)) over (order by d.day) as cum_users
from d left join s on s.day = d.day
order by d.day;

-- 3. Weekly new signups / cumulative / WAU / quiz volume (weeks start Monday)
with weeks as (
  select generate_series(
    date_trunc('week', '2026-01-19'::date),
    date_trunc('week', current_date),
    interval '1 week'
  )::date as wk
),
signups as (
  select date_trunc('week', created_at)::date as wk, count(*) as n
  from auth.users group by 1
),
wau as (
  select date_trunc('week', active_date)::date as wk, count(distinct user_id) as n
  from public.user_activity_logs group by 1
),
quiz as (
  select date_trunc('week', active_date)::date as wk,
         sum(quiz_count) as quizzes, sum(correct_count) as correct
  from public.user_activity_logs group by 1
)
select w.wk,
       coalesce(s.n, 0)                              as new_users,
       sum(coalesce(s.n, 0)) over (order by w.wk)    as cum_users,
       coalesce(a.n, 0)                              as wau,
       coalesce(q.quizzes, 0)                        as quizzes,
       coalesce(q.correct, 0)                        as correct
from weeks w
left join signups s on s.wk = w.wk
left join wau     a on a.wk = w.wk
left join quiz    q on q.wk = w.wk
order by w.wk;

-- 4. Monthly active users vs. cumulative registrations
with m as (
  select generate_series('2026-02-01'::date, date_trunc('month', current_date), interval '1 month')::date as mo
)
select m.mo,
  (select count(distinct user_id) from public.user_activity_logs l
     where l.active_date >= m.mo and l.active_date < m.mo + interval '1 month') as mau,
  (select count(*) from auth.users u where u.created_at < m.mo + interval '1 month') as cum_users
from m order by 1;
