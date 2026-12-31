package com.zaylab.zayapp;

import java.io.UnsupportedEncodingException;
import java.net.URI;
import java.net.URISyntaxException;
import java.net.URLDecoder;

/** 웹 공유 링크와 직접 실행 스키마를 같은 앱 ID, 사이트 주소 쌍으로 변환한다. */
final class ZayAppLink {
    private static final String HOME = "https://zayapphome.com/";

    static String parse(String raw) {
        if (raw == null || raw.isEmpty() || raw.length() > 16384) return null;
        try {
            URI link = new URI(raw);
            if (link.isOpaque() || link.getRawFragment() != null) return null;
            boolean web = "https".equals(link.getScheme());
            if (web) {
                if (!"zayapphome.com".equalsIgnoreCase(link.getRawAuthority())
                        || !"/mobile/".equals(link.getRawPath())) return null;
            } else if (!"zayapp".equals(link.getScheme())) return null;

            String app = null, site = null;
            if (link.getRawQuery() != null) {
                for (String pair : link.getRawQuery().split("&", -1)) {
                    int eq = pair.indexOf('=');
                    if (eq <= 0 || eq + 1 >= pair.length()) return null;
                    String key = pair.substring(0, eq);
                    String value = URLDecoder.decode(pair.substring(eq + 1), "UTF-8");
                    if ("app".equals(key) && app == null && value.matches("[A-Za-z0-9_-]{1,128}"))
                        app = value;
                    else if (web && "url".equals(key) && site == null)
                        site = value;
                    else return null;
                }
            }
            // 직접 스키마에서는 주소에 보이는 사이트만 연다. url= 덮어쓰기는 받지 않는다.
            if (!web) {
                if (link.getRawAuthority() == null) return null;
                site = "https://" + link.getRawAuthority() + link.getRawPath();
            }
            String address = site == null ? HOME : siteAddress(new URI(site));
            if (address == null) return null;
            return (app == null ? "" : app) + "\n" + address;
        } catch (IllegalArgumentException | URISyntaxException | UnsupportedEncodingException ignored) {
            return null;
        }
    }

    private static String siteAddress(URI site) {
        if (!("https".equalsIgnoreCase(site.getScheme()) || "http".equalsIgnoreCase(site.getScheme()))
                || site.isOpaque() || site.getHost() == null || site.getRawUserInfo() != null
                || site.getRawQuery() != null || site.getRawFragment() != null
                || site.getPort() == 0 || site.getPort() > 65535
                || site.getRawAuthority().endsWith(":") || site.getRawAuthority().contains("%")) return null;
        String raw = site.getRawPath(), path = site.getPath();
        if (path.indexOf('\\') >= 0 || path.indexOf('\ufffd') >= 0
                || raw.matches("(?is).*%(2f|5c|25).*")) return null;
        for (int i = 0; i < path.length(); ++i)
            if (Character.isISOControl(path.charAt(i))) return null;
        for (String part : path.split("/"))
            if (".".equals(part) || "..".equals(part)) return null;
        String normalized = "https://" + site.getRawAuthority() + raw;
        return normalized.endsWith("/") ? normalized : normalized + "/";
    }
}
