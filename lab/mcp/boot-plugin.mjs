// Plugin for the Portfoliator MCP server (lab/portfoliator/tools/mcp/server.mjs): after every pofo_boot, a card's CONFIG.SYS and
// AUTOEXEC.BAT run as on a Portfolio set up with them (rig.mjs, bootFromCard). Register once per machine, from the repository root:
//   claude mcp add pofo-lab -e POFO_MCP_PLUGIN="$PWD/lab/mcp/boot-plugin.mjs" -- node "$PWD/lab/portfoliator/tools/mcp/server.mjs"
import { bootFromCard } from '../rig.mjs';

export default ({ afterBoot }) => { afterBoot.push((ctx) => bootFromCard(ctx)); };
