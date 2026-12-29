using System.Runtime.InteropServices;
using System.Globalization;
using ImmichFrame.Core.Models;
using ImmichFrame.Core.Interfaces;

namespace ImmichFrame.WebApi.Native;

// Owns SDL on one dedicated thread; shares the server's existing logic/settings graph.
public sealed class NativeDisplayService(
    IImmichFrameLogic logic, IClientSettings settings,
    ILogger<NativeDisplayService> logger) : IHostedService
{
    private readonly CancellationTokenSource stop = new();
    private Thread? thread;
    public Task StartAsync(CancellationToken cancellationToken)
    {
        thread = new Thread(Run) { IsBackground = true, Name = "ImmichFrame display" };
        thread.Start();
        return Task.CompletedTask;
    }
    public async Task StopAsync(CancellationToken cancellationToken)
    {
        stop.Cancel();
        while (thread?.IsAlive == true)
            await Task.Delay(100, cancellationToken);
    }
    private void Run()
    {
        var path = Path.Combine(Environment.GetEnvironmentVariable("IMMICHFRAME_NATIVE_TEMP") ?? "/dev/shm", $"immichframe-native-{Environment.ProcessId}.image");
        try
        {
            if (frame_open(800, 600) != 0) throw new Exception(Error());
            frame_draw("Starting ImmichFrame…", 0);
            var next = DateTime.UtcNow;
            var lastText = "";
            var lastFill = -1;
            AssetResponseDto? currentAsset = null;
            var lastMetadata = "";
            var lastFormatError = "";
            while (!stop.IsCancellationRequested)
            {
                var frameBegan = Environment.TickCount64;
                var fill = settings.ImageFill ? 1 : 0;
                bool changed = frame_effects(settings.TransitionDuration, settings.Interval,
                    settings.ImageZoom ? 1 : 0, settings.ImagePan ? 1 : 0) != 0;
                if (DateTime.UtcNow >= next)
                {
                    try
                    {
                        var asset = logic.GetNextAsset().GetAwaiter().GetResult();
                        if (asset != null && asset.Type == ImmichFrame.Core.Models.AssetTypeEnum.Image)
                        {
                            var response = logic.GetAsset(asset.Id, asset.Type).GetAwaiter().GetResult();
                            using (response.Owner)
                            using (response.FileStream)
                            {
                                using (var file = File.Create(path))
                                {
                                    // Bound the compressed download too. No SD writes or history cache.
                                    var buffer = new byte[65536];
                                    int total = 0, count;
                                    while ((count = response.FileStream.ReadAsync(buffer.AsMemory(), stop.Token).AsTask().GetAwaiter().GetResult()) > 0)
                                    {
                                        total += count;
                                        if (total > 16 * 1024 * 1024) throw new IOException("Native photo exceeds 16 MiB download limit");
                                        file.Write(buffer, 0, count);
                                    }
                                }
                                if (frame_photo(path, settings.ImageFill ? 1 : 0) != 0)
                                    throw new Exception(Error());
                            }
                            File.Delete(path);
                            currentAsset = asset;
                            if (asset.ExifInfo == null && (settings.ShowPhotoDate || settings.ShowImageLocation))
                            {
                                try { currentAsset = logic.GetAssetInfoById(asset.Id).GetAwaiter().GetResult(); }
                                catch (Exception ex) { logger.LogWarning(ex, "Photo metadata unavailable"); }
                            }
                            changed = true;
                            next = DateTime.UtcNow.AddSeconds(Math.Max(1, settings.Interval));
                        }
                        else next = DateTime.UtcNow.AddSeconds(1); // Skip videos for now.
                    }
                    catch (OperationCanceledException) when (stop.IsCancellationRequested) { break; }
                    catch (Exception ex)
                    {
                        logger.LogWarning(ex, "Native photo update failed; retaining previous photo");
                        next = DateTime.UtcNow.AddSeconds(10);
                    }
                }
                var text = settings.ShowClock ? DateTime.Now.ToString("HH:mm  ddd d MMM") : "";
                string photoDate = "";
                if (settings.ShowPhotoDate && currentAsset?.ExifInfo?.DateTimeOriginal is { } taken)
                {
                    CultureInfo culture;
                    try { culture = CultureInfo.GetCultureInfo(settings.Language); }
                    catch (CultureNotFoundException) { culture = CultureInfo.InvariantCulture; }
                    try { photoDate = PhotoDateFormatter.Format(taken, settings.PhotoDateFormat ?? "MM/dd/yyyy", culture); }
                    catch (FormatException ex)
                    {
                        if (lastFormatError != settings.PhotoDateFormat)
                            logger.LogWarning(ex, "Unsupported native photo date format; using ISO date");
                        lastFormatError = settings.PhotoDateFormat ?? "";
                        photoDate = taken.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture);
                    }
                }
                var exif = currentAsset?.ExifInfo;
                var location = settings.ShowImageLocation && exif != null
                    ? string.Join(", ", (settings.ImageLocationFormat ?? "City,State,Country")
                        .Split(',').Select(part => part.Trim().ToLowerInvariant() switch
                        {
                            "city" => exif.City, "state" => exif.State, "country" => exif.Country, _ => null
                        }).Where(value => !string.IsNullOrWhiteSpace(value))) : "";
                var metadata = photoDate + "\n" + location;
                if (metadata != lastMetadata)
                {
                    frame_metadata(photoDate, location);
                    lastMetadata = metadata;
                    changed = true;
                }
                var animating = frame_animation_active() != 0;
                if (changed || text != lastText || fill != lastFill || animating)
                {
                    if (frame_draw(text, settings.ImageFill ? 1 : 0) != 0) break;
                    lastText = text;
                    lastFill = fill;
                }
                var wait = animating ? Math.Max(1, 50 - (Environment.TickCount64 - frameBegan)) : 250;
                stop.Token.WaitHandle.WaitOne((int)wait);
            }
        }
        catch (Exception ex) { logger.LogError(ex, "Native display stopped; web administration remains available"); }
        finally
        {
            try { File.Delete(path); frame_close(); }
            catch (Exception ex) { logger.LogWarning(ex, "Native display cleanup failed"); }
        }
    }
    [DllImport("immichframe-display")] private static extern int frame_effects(double duration, double interval, int zoom, int pan);
    [DllImport("immichframe-display")] private static extern int frame_animation_active();
    private static string Error() => Marshal.PtrToStringUTF8(frame_error()) ?? "SDL failure";
    [DllImport("immichframe-display")] private static extern void frame_metadata([MarshalAs(UnmanagedType.LPUTF8Str)] string date, [MarshalAs(UnmanagedType.LPUTF8Str)] string location);
    [DllImport("immichframe-display")] private static extern int frame_open(int width, int height);
    [DllImport("immichframe-display")] private static extern int frame_photo([MarshalAs(UnmanagedType.LPUTF8Str)] string path, int fill);
    [DllImport("immichframe-display")] private static extern int frame_draw([MarshalAs(UnmanagedType.LPUTF8Str)] string text, int fill);
    [DllImport("immichframe-display")] private static extern IntPtr frame_error();
    [DllImport("immichframe-display")] private static extern void frame_close();
}
