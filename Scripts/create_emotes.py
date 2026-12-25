"""Authors the five comedic emotes and Mom's Lego hop in /Game/House/Animation/Emotes, and the acting of the home screen
and the cutscenes in Stage.

The poses live in UHouseEditorTools::AuthorEmote (HouseEditorTools.cpp); rerun this after changing them,
or only some of them with --only KidSulk,KidRattle.
They are built on the mannequin, and the characters' retargeters carry them over to the baby and Mom.
"""
import sys

import unreal as ue

IDLE = '/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
FOLDER = '/Game/House/Animation'
KINDS = {
    'Emotes/A_Emote': ('PointAndLaugh', 'Tantrum', 'FingerWag', 'VictoryDance', 'SpinTPose', 'LegoHop'),
    # Mom's loop follows the times in HouseStageShow.h.
    'Stage/A_Stage': ('MomWait', 'MomSlap', 'KidPeek', 'KidInnocent', 'KidBounce', 'Toot', 'Startle',
                        'MomSlump', 'KidSulk', 'KidRattle'),
}


def main():
    library = ue.EditorAssetLibrary
    idle = library.load_asset(IDLE)
    only = set(sys.argv[sys.argv.index('--only') + 1].split(',')) if '--only' in sys.argv else None
    for prefix, kind in ((prefix, kind) for prefix, kinds in KINDS.items() for kind in kinds):
        if only and kind not in only:
            continue
        path = f'{FOLDER}/{prefix}_{kind}'
        sequence = library.load_asset(path) if library.does_asset_exist(path) else library.duplicate_asset(IDLE, path)
        if not sequence or not ue.HouseEditorTools.author_emote(sequence, idle, kind):
            raise RuntimeError(f'Could not author {path}')
        library.save_asset(path, only_if_is_dirty=False)
        ue.log_warning(f'EMOTE {path}: {sequence.get_play_length():.2f}s')


if __name__ == '__main__':
    main()
