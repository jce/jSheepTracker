mariadb-dump --single-transaction jst | gzip > jst-backup-$(date +%F).sql.gz
