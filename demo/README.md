# MierComputer browser demo

This demo runs the interpreter firmware on a simulated AT90S1200 in the browser, with the board and a terminal on one page.

## Play without a build

The branch `gh-pages` contains the built site:

```sh
git clone --single-branch --branch gh-pages <repository> miercomputer-demo
python3 -m http.server -d miercomputer-demo
```

Open <http://localhost:8000>.

`www/demo.css` gives the page the look of [DevicePortal](https://github.com/atoomnetmarc/DevicePortal).

## Build and run

You need [Emscripten](https://emscripten.org/) and curl. First build MierComputer with the steps in the [README](../README.md), with `RVE` set. Then run in this folder:

```sh
./build.sh
python3 -m http.server -d dist
```

`SIMAVR` and `EMCC` set another simavr checkout (an absolute path) and another Emscripten compiler.

## Publish

Each publication replaces the one commit of `gh-pages`:

```sh
./build.sh
touch dist/.nojekyll
git -C dist init -b gh-pages
git -C dist add .
git -C dist commit -m "Publish demo"
git -C dist push --force "$(git remote get-url origin)" gh-pages
```

For GitHub Pages, choose the branch `gh-pages` and the folder `/` in the settings of the repository.

## License

The files in this folder have the license of MierComputer, Apache-2.0. simavr is GPL-3.0, so the compiled `emulator.wasm` is available under the GPL-3.0. Its source is this repository and the `EOL` branch of simavr. xterm.js has the MIT license. The folder `dist/licenses` contains the license texts.
