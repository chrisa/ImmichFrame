using System.Globalization;
using System.Text;

namespace ImmichFrame.WebApi.Native;

// ImmichFrame web settings use date-fns tokens, not .NET format strings.
internal static class PhotoDateFormatter
{
    internal static string Format(DateTimeOffset date, string pattern, CultureInfo culture)
    {
        var result = new StringBuilder();
        for (int i = 0; i < pattern.Length;)
        {
            if (pattern[i] == '\'')
            {
                i++;
                if (i < pattern.Length && pattern[i] == '\'') { result.Append('\''); i++; continue; }
                bool closed = false;
                while (i < pattern.Length)
                {
                    if (pattern[i] != '\'') { result.Append(pattern[i++]); continue; }
                    i++;
                    if (i < pattern.Length && pattern[i] == '\'') { result.Append('\''); i++; }
                    else { closed = true; break; }
                }
                if (!closed) throw new FormatException("Unclosed date literal");
                continue;
            }
            if (!char.IsAsciiLetter(pattern[i])) { result.Append(pattern[i++]); continue; }
            int start = i++;
            while (i < pattern.Length && pattern[i] == pattern[start]) i++;
            string token = pattern[start..i];
            string format = token switch
            {
                "y" or "yyyy" => "yyyy", "yy" => "yy",
                "M" => "%M", "MM" => "MM", "MMM" => "MMM", "MMMM" => "MMMM",
                "L" => "%M", "LL" => "MM", "LLL" => "MMM", "LLLL" => "MMMM",
                "d" => "%d", "dd" => "dd",
                "E" or "EE" or "EEE" or "eee" => "ddd", "EEEE" or "eeee" => "dddd",
                "H" => "%H", "HH" => "HH", "h" => "%h", "hh" => "hh",
                "m" => "%m", "mm" => "mm", "s" => "%s", "ss" => "ss", "a" or "aa" => "tt",
                "P" => culture.DateTimeFormat.ShortDatePattern,
                "PP" => "MMM d, yyyy", "PPP" or "PPPP" => culture.DateTimeFormat.LongDatePattern,
                _ => throw new FormatException($"Unsupported native date token '{token}'")
            };
            result.Append(date.ToString(format, culture));
        }
        return result.ToString();
    }
}
