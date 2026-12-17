# Steam Workshop resource packs

## Import a pack

Open **Packs**, choose **Import pack**, paste a Steam Workshop link or item ID and choose **Download from Steam**. You can also browse the Steam Workshop source in Explore. The pack page links back to Steam.

If an archive contains several pack.json files, select the subpacks to install. The first entry has the highest texture priority. Invalid entries show an explanation and cannot be selected. Reimporting a pack preserves its enabled state and position.

## Download paths

The importer requests public item details through Steam's GetPublishedFileDetails endpoint. It checks the item status and Terraria app ID (105600). Direct downloads use HTTPS on supported Steam CDN hosts with up to five redirects. The client checks the archive signature and declared size, with a 15-second connection timeout, a 30-second read timeout and a ten-minute overall limit.

Items without a direct file URL use anonymous SteamPipe access to retrieve the depot manifest and chunks. The client checks SHA-1 and CRC values. No personal Steam account or API key is required.

## Archive handling

Steam imports accept textures, fonts, sounds and music. The importer rejects mod code, mismatched Workshop identities and paths outside the extraction directory. Limits are 30,000 entries, 512 MB compressed, 512 MB per file and 2 GB expanded.

Single packs keep their existing Workshop ID or author and name. For multi-pack archives, the importer appends the relative subpack path to the ID so sibling packs can be updated independently.
